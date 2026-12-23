#pragma once

#include <condition_variable>
#include <cstddef>
#include <mutex>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/JobSystem.hpp"

namespace haylen::core {

class ScheduledTask;

// The ready tasks of one pool, in the order they became ready, which the runners that the queue posts to the pool take one at a time. A waiter takes a task out of the queue when it runs the task itself, and the queue keeps at most one runner waiting in the pool, which posts the next when it starts while tasks still wait. So a task that a waiter ran goes back to the store at once, and the backlog of the pool never grows with how slow its workers are. With an executor, each runner is a turn of the executor, which the queue counts until the executor releases it.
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

    // Waits until the executor released every turn of the queue, which a closed queue posts no more of.
    void waitForTurns() noexcept;

  private:
    // Takes the next task and runs it, unless a waiter claimed it first, and first posts the next runner while tasks still wait.
    void runNext();

    // Hands a runner to the pool, and reports a pool that cannot take it, whose tasks the waits then run.
    void postRunner();

    void postTurn();
    void takeTurn() noexcept;
    void endTurn() noexcept;

    static HaylenResult invokeTurn(void* user, const HaylenStruct* arguments, HaylenError* error) noexcept;
    static void releaseTurn(void* user) noexcept;

    [[nodiscard]] ScheduledTask* popFront() noexcept;
    void unlink(ScheduledTask& task) noexcept;

    JobSystem& jobs;
    JobSystem::Pool pool;

    // Guards the list, the runner that waits in the pool, the turns that the executor holds and whether the queue closed.
    std::mutex mutex;
    std::condition_variable turnsEnded;
    ScheduledTask* first = nullptr;
    ScheduledTask* last = nullptr;
    std::size_t turns = 0;
    bool runnerWaiting = false;
    bool closed = false;
};

} // namespace haylen::core
