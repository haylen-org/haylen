#pragma once

#include <mutex>

#include "haylen/core/JobSystem.hpp"

namespace haylen::core {

class ScheduledTask;

// The ready tasks of one pool, in the order they became ready, which the runners that the queue posts to the pool take one at a time. A waiter takes a task out of the queue when it runs the task itself, and the queue keeps at most one runner waiting in the pool, which posts the next when it starts while tasks still wait. So a task that a waiter ran goes back to the store at once, and the backlog of the pool never grows with how slow its workers are.
class ReadyQueue final {
  public:
    ReadyQueue(JobSystem& owningJobs, JobSystem::Pool target) noexcept;

    ReadyQueue(const ReadyQueue&) = delete;
    ReadyQueue& operator=(const ReadyQueue&) = delete;

    // Makes the task ready with the reference that the queue holds while it waits, and answers false when the queue closed, which leaves the task ready and its reference to the caller.
    [[nodiscard]] bool push(ScheduledTask& task);

    // Takes out a task that a waiter claimed, and lets go of the reference of the queue when it still held the task.
    void remove(ScheduledTask& task) noexcept;

    // Refuses every later task and cancels the ones that wait.
    void close();

  private:
    // Takes the next task and runs it, unless a waiter claimed it first, and first posts the next runner while tasks still wait.
    void runNext();

    // Hands a runner to the pool, and reports a pool that cannot take it, whose tasks the waits then run.
    void postRunner();

    [[nodiscard]] ScheduledTask* popFront() noexcept;
    void unlink(ScheduledTask& task) noexcept;

    JobSystem& jobs;
    JobSystem::Pool pool;

    // Guards the list, the runner that waits in the pool and whether the queue closed.
    std::mutex mutex;
    ScheduledTask* first = nullptr;
    ScheduledTask* last = nullptr;
    bool runnerWaiting = false;
    bool closed = false;
};

} // namespace haylen::core
