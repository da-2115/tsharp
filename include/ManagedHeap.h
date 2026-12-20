// ManagedHeap.h (cycle collection for the bytecode VM)
// T# v3.1.0 
// Dylan Armstrong, 2026

#pragma once

#include "TaskValue.h"
#include "Value.h"

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <optional>
#include <variant>

namespace tsharp {

// The bytecode VM uses these representations inside Value's std::any
struct BytecodeInstance {
	size_t class_index = 0;
	std::vector<Value> fields;
};

struct BytecodeCallable {
	enum class Kind { Method, PrimitiveCast };
	Kind kind = Kind::Method;
	size_t function_index = 0;
	Value receiver;
	std::string primitive_name;
};

// One heap per root VM, shared by all its spawned workers. The registry is
// weak: ordinary acyclic objects still die immediately through shared_ptr.
class ManagedHeap {
  public:
	// Weak type alias, uses weak ptrs. Useful to break the circular data structures issues Ash noticed while testing
	using Weak = std::variant<std::weak_ptr<Array>, std::weak_ptr<BytecodeInstance>, std::weak_ptr<TaskValue>>;

	// Allocate - template method takes a type of T
	template<class T> 
	std::shared_ptr<T> allocate() {
		auto object = std::make_shared<T>();

		std::lock_guard lock(mutex);

		registry.emplace_back(std::weak_ptr<T>(object));

		++allocations;

		// Even during concurrent workloads, don't retain unbounded numbers
		// of expired weak control blocks for ordinary acyclic allocations.
		if (registry.size() >= next_prune) {
			prune_expired();

			next_prune = registry.size() * 2 + 256;
		}

		return object;
	}

	// A reference written to a managed object may introduce a cycle.
	bool note_edge(const Value& value);
	bool should_collect() const;
	bool may_have_cycles() const;

	// All collection calls occur at VM safe points. If another mutator is
	// running, defer rather than reading a graph it may be modifying.
	// nullopt means deferred; 0 means a successful pass reclaimed nothing.
	std::optional<size_t> collect();

	// Other ManagedHeap data type methods
	void enter_mutator();
	void leave_mutator();
	void reserve_worker();
	void finish_worker();
	void complete_worker(TaskHandle& task, Value result, std::exception_ptr failure);
	void wait_for_workers();
	void print_stats() const;
	size_t live_objects() const;

  private:
	void prune_expired();

	mutable std::mutex mutex;

	std::condition_variable workers_done;

	size_t active_mutators = 0;
	size_t pending_workers = 0;

	std::vector<Weak> registry;
	size_t next_prune = 256;

	std::atomic<size_t> allocations{0};
	std::atomic<bool> possible_cycles{false};

	size_t collections = 0;
	size_t reclaimed = 0;
	size_t deferred = 0;
};

}
