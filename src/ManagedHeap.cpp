// ManagedHeap.cpp (Mark and Sweep GC)
// T# v3.1.0
// Dylan Armstrong, 2026

#include "ManagedHeap.h"

#include <algorithm>
#include <iostream>
#include <type_traits>
#include <unordered_map>

namespace tsharp {
namespace {

// Strong type alias - uses variant of shared ptrs to tsharp::Array, tsharp::BytecodeInstance and TaskHandle
using Strong = std::variant<std::shared_ptr<Array>, std::shared_ptr<BytecodeInstance>, TaskHandle>;

// Inspect without copying a shared_ptr: every internal owning reference
// must be counted exactly once, including bound method receivers.
const void* managed_target(const Value& value) {
	const Value* current = &value;

	for (;;) {
		if (const auto* array = std::get_if<std::shared_ptr<Array>>(&current->raw())) {
			return array->get();
		}

		const auto* payload = std::get_if<std::any>(&current->raw());

		if (!payload) {
			return nullptr;
		}

		if (const auto* instance = std::any_cast<std::shared_ptr<BytecodeInstance>>(payload)) {
			return instance->get();
		}

		if (const auto* task = std::any_cast<TaskHandle>(payload)) {
			return task->get();
		}

		if (const auto* callable = std::any_cast<BytecodeCallable>(payload)) {
			current = &callable->receiver;
			continue;
		}

		// Unknown/legacy native values are opaque, conservatively treated as
		// external owners of any managed objects they happen to hold.
		return nullptr;
	}
}

// Node data type
struct Node {
	Strong object;
	std::vector<size_t> edges;
	size_t incoming = 0;
	bool marked = false;
};

}

bool ManagedHeap::note_edge(const Value& value) {
	if (!managed_target(value)) {
		return false;
	}

	possible_cycles.store(true, std::memory_order_relaxed);

	return true;
}

// Should collect garbage? 
bool ManagedHeap::should_collect() const {
	return allocations.load(std::memory_order_relaxed) >= 256 || may_have_cycles();
}

// Does managed heap have cycles?
bool ManagedHeap::may_have_cycles() const {
	return possible_cycles.load(std::memory_order_relaxed);
}

// Prune/kill expired
void ManagedHeap::prune_expired() {
	std::erase_if(registry, [](const Weak& weak) { return std::visit([](const auto& ptr) { return ptr.expired(); }, weak); });
}

// Collect the garbage
std::optional<size_t> ManagedHeap::collect() {
	std::lock_guard lock(mutex);

	if (active_mutators != 1) {
		++deferred;

		return std::nullopt;
	}

	// Keep exactly one strong pin per live registry entry. Holding all pins
	// until after sweeping avoids dangling pointers and recursive destruction
	// of a partially dismantled graph.
	prune_expired();

	std::vector<Node> nodes;
	nodes.reserve(registry.size());

	std::unordered_map<const void*, size_t> indices;
	indices.reserve(registry.size());

	for (const auto& weak : registry) {
		std::visit([&](const auto& ptr) {
			if (auto strong = ptr.lock()) {
				const auto* address = strong.get();

				if (indices.emplace(address, nodes.size()).second) {
					nodes.push_back(Node{Strong(std::move(strong)), {}, 0, false});
				}
			}
		}, weak);
	}

	// Count all internal edges, including repeated references to the same
	// target. Values on VM stacks, in locals/globals/constants, in-flight
	// arguments, and C++ handles are *not* subtracted. They are roots.
	for (auto& node : nodes) {
		const auto edge = [&](const Value& value) {
			const auto found = indices.find(managed_target(value));

			if (found != indices.end()) {
				node.edges.push_back(found->second);

				++nodes[found->second].incoming;
			}
		};

		std::visit([&](const auto& ptr) {
			using T = typename std::decay_t<decltype(ptr)>::element_type;

			if constexpr (std::is_same_v<T, Array>) {
				for (const auto& value : ptr->elements) {
						edge(value);
				}
			} else if constexpr (std::is_same_v<T, BytecodeInstance>) {
				for (const auto& value : ptr->fields) {
						edge(value);
				}
			} else {
				// Workers cannot publish while this collector is scanning.
				edge(ptr->result);
			}
		}, node.object);
	}

	std::vector<size_t> work;
	work.reserve(nodes.size());

	for (size_t i = 0; i < nodes.size(); ++i) {
		const auto count = std::visit([](const auto& ptr) { 
			return ptr.use_count(); 
		}, nodes[i].object);

		// A mismatch is conservatively a root, including unexpected
		// ownership patterns. The +1 is the collector's snapshot pin.
		if (count < 0 || static_cast<size_t>(count) != nodes[i].incoming + 1) {
			nodes[i].marked = true;
			work.push_back(i);
		}
	}

	// Iterative marking avoids overflowing the C++ stack on deep graphs.
	while (!work.empty()) {
		const auto index = work.back();
		work.pop_back();

		for (const auto child : nodes[index].edges) {
			if (!nodes[child].marked) {
				nodes[child].marked = true;
				work.push_back(child);
			}
		}
	}

	// Determine whether the surviving graph contains any cycles (Kahn's
	// algorithm). Acyclic heaps need no periodic graph scans until another
	// managed edge is inserted. All allocations occur before we mutate data.
	std::vector<size_t> indegree(nodes.size(), 0);
	size_t survivors = 0;

	for (const auto& node : nodes) {
		if (!node.marked) {
			continue;
		}

		++survivors;

		for (const auto child : node.edges) {
			++indegree[child];
		}
	}

	for (size_t i = 0; i < nodes.size(); ++i) {
		if (nodes[i].marked && indegree[i] == 0) {
			work.push_back(i);
		}
	}

	size_t acyclic = 0;
	while (!work.empty()) {
		const auto index = work.back();
		work.pop_back();

		++acyclic;

		for (const auto child : nodes[index].edges) {
			if (--indegree[child] == 0) {
				work.push_back(child);
			}
		}
	}

	// Sweep unreachable containers, releasing strings and all outgoing
	// references. No live object is modified. Pins are released afterwards.
	size_t swept = 0;

	for (auto& node : nodes) {
		if (node.marked) {
			continue;
		}

		++swept;

		std::visit([](auto& ptr) {
			using T = typename std::decay_t<decltype(ptr)>::element_type;

			if constexpr (std::is_same_v<T, Array>) {
				ptr->elements.clear();
			} else if constexpr (std::is_same_v<T, BytecodeInstance>) {
				ptr->fields.clear();
			} else {
				ptr->result = Value();
				ptr->failure = nullptr;
			}
		}, node.object);
	}

	nodes.clear();

	prune_expired();

	possible_cycles.store(acyclic != survivors, std::memory_order_relaxed);
	allocations.store(0, std::memory_order_relaxed);
	next_prune = registry.size() * 2 + 256;

	++collections;
	reclaimed += swept;

	return swept;
}

void ManagedHeap::enter_mutator() {
	std::lock_guard lock(mutex);

	++active_mutators;
}

void ManagedHeap::leave_mutator() {
	std::lock_guard lock(mutex);

	--active_mutators;
}

void ManagedHeap::reserve_worker() {
	std::lock_guard lock(mutex);

	++pending_workers;
	++active_mutators;
}

void ManagedHeap::finish_worker() {
	std::lock_guard lock(mutex);

	--active_mutators;
	--pending_workers;

	workers_done.notify_all();
}

// Publish completion and retire the worker under the same coordination lock.
// A waiter returning from await must reacquire this lock before using results,
// so it cannot race a collector with the worker's final publication.
void ManagedHeap::complete_worker(TaskHandle& task, Value result, std::exception_ptr failure) {
	std::lock_guard lock(mutex);

	if (failure) {
		task->fail(std::move(failure));
	} 
	
	else {
		note_edge(result);
		task->complete(std::move(result));
	}

	task.reset();

	--active_mutators;
	--pending_workers;

	workers_done.notify_all();
}

void ManagedHeap::wait_for_workers() {
	std::unique_lock lock(mutex);

	// This VM is parked: its remaining C++ handles remain external roots.
	--active_mutators;

	workers_done.wait(lock, [this] { 
		return pending_workers == 0; 
	});

	++active_mutators;
}

size_t ManagedHeap::live_objects() const {
	std::lock_guard lock(mutex);
	size_t live = 0;

	for (const auto& weak : registry) {
		if (!std::visit([](const auto& ptr) { return ptr.expired(); }, weak)) {
			++live;
		}
	}

	return live;
}

// Print garbage collection statistics
void ManagedHeap::print_stats() const {
	std::lock_guard lock(mutex);
	size_t live = 0;

	for (const auto& weak : registry) {
		if (!std::visit([](const auto& ptr) { return ptr.expired(); }, weak)) {
			++live;
		}
	}
	
	// Print stats to screen
	std::cerr << "[GC] collections=" << collections << " reclaimed=" << reclaimed << " live=" << live << " deferred=" << deferred << std::endl;
}

}
