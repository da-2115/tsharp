// TaskValue.h
// v3.1.0
// Dylan Armstrong, 2026

#pragma once

#include "Value.h"

#include <condition_variable>
#include <exception>
#include <memory>
#include <mutex>
#include <utility>

namespace tsharp {

class ManagedHeap;

// The result is explicit (rather than hidden in a shared_future), so the
// collector can see references from a completed task into the object graph.
class TaskValue {
  public:
	void complete(Value value) {
		{
			std::lock_guard lock(mutex);
			result = std::move(value);
			ready = true;
		}

		changed.notify_all();
	}

	void fail(std::exception_ptr error) {
		{
			std::lock_guard lock(mutex);
			failure = std::move(error);
			ready = true;
		}

		changed.notify_all();
	}

	// Waiting alone never reads/copies the result. A VM may park its mutator
	// while blocked, then resume before calling get().
	void wait() {
		std::unique_lock lock(mutex);
		
		changed.wait(lock, [this] { return ready; });
	}

	Value get() {
		std::lock_guard lock(mutex);

		if (failure) {
			std::rethrow_exception(failure);
		}

		return result;
	}

  private:
	friend class ManagedHeap;

	std::mutex mutex;
	std::condition_variable changed;
	Value result;
	std::exception_ptr failure;
	bool ready = false;
};

using TaskHandle = std::shared_ptr<TaskValue>;

}
