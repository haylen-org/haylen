#include "core/TaskStore.hpp"

namespace haylen::core {

ScheduledTask& TaskStore::take() {
    const std::scoped_lock lock(mutex);
    if (unused.empty()) {
        std::unique_ptr<ScheduledTask[]>& chunk = chunks.emplace_back(std::make_unique<ScheduledTask[]>(kChunkTasks));
        unused.reserve(chunks.size() * kChunkTasks);
        for (std::size_t index = 0; index < kChunkTasks; ++index) {
            chunk[index].edges.reserve(ScheduledTask::kReservedEdges);
            unused.push_back(&chunk[index]);
        }
    }

    ScheduledTask* task = unused.back();
    unused.pop_back();
    task->inUse = true;
    return *task;
}

// The list has room for every record of the chunks, so giving one back never allocates.
void TaskStore::giveBack(ScheduledTask& task) noexcept {
    const std::scoped_lock lock(mutex);
    task.inUse = false;
    unused.push_back(&task);
}

void TaskStore::refuse(ScheduledTask& task) noexcept {
    task.nextRefused = refused.load(std::memory_order_relaxed);
    while (!refused.compare_exchange_weak(task.nextRefused, &task, std::memory_order_acq_rel)) {}
}

ScheduledTask* TaskStore::collect() {
    ScheduledTask* listed = nullptr;
    const std::scoped_lock lock(mutex);
    for (const std::unique_ptr<ScheduledTask[]>& chunk : chunks) {
        for (std::size_t index = 0; index < kChunkTasks; ++index) {
            ScheduledTask& task = chunk[index];
            if (task.inUse && task.tryRetain()) {
                task.nextSwept = listed;
                listed = &task;
            }
        }
    }

    return listed;
}

// A cancelled task finishes, which makes the tasks after it ready, and the stopped job system refuses those to this store, so the loop runs until the cancels make no task ready anymore.
void TaskStore::cancelReady() {
    ScheduledTask* listed = collect();
    while (listed != nullptr) {
        ScheduledTask* const next = listed->nextSwept;
        (void)listed->cancel();
        listed->release();
        listed = next;
    }

    cancelRefused();
}

void TaskStore::cancelRefused() {
    for (ScheduledTask* listed = refused.exchange(nullptr, std::memory_order_acq_rel); listed != nullptr; listed = refused.exchange(nullptr, std::memory_order_acq_rel)) {
        while (listed != nullptr) {
            ScheduledTask* const next = listed->nextRefused;
            (void)listed->cancel();
            listed->release();
            listed = next;
        }
    }
}

void TaskStore::releasePosted() {
    ScheduledTask* listed = collect();
    while (listed != nullptr) {
        ScheduledTask* const next = listed->nextSwept;
        if (listed->takePosted()) {
            listed->release();
        }

        listed->release();
        listed = next;
    }
}

} // namespace haylen::core
