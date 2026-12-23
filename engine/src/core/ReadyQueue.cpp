#include "core/ReadyQueue.hpp"

#include <exception>
#include <utility>

#include "core/ScheduledTask.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/JobsClient.hpp"
#include "varn/runtime/Scheduler.h"

namespace haylen::core {

ReadyQueue::ReadyQueue(JobSystem& owningJobs, JobSystem::Pool target) noexcept : jobs(owningJobs), pool(target) {}

// The task reads as ready only once it is in the list, under the lock, so a runner that takes it finds it ready unless a waiter claimed it, and a waiter that claims it finds it in the list or already taken by a runner.
bool ReadyQueue::push(ScheduledTask& task) {
    bool postsRunner = false;
    {
        const std::scoped_lock lock(mutex);
        if (closed) {
            task.becomeReady();
            return false;
        }

        task.previousReady = last;
        task.queued = true;
        if (last != nullptr) {
            last->nextReady = &task;
        } else {
            first = &task;
        }

        last = &task;
        task.becomeReady();
        postsRunner = !runnerWaiting;
        runnerWaiting = true;
    }

    if (postsRunner) {
        postRunner();
    }

    return true;
}

void ReadyQueue::remove(ScheduledTask& task) noexcept {
    {
        const std::scoped_lock lock(mutex);
        if (!task.queued) {
            return;
        }

        unlink(task);
    }

    task.release();
}

void ReadyQueue::close() {
    ScheduledTask* waiting = nullptr;
    {
        const std::scoped_lock lock(mutex);
        closed = true;
        waiting = first;
        for (ScheduledTask* task = first; task != nullptr; task = task->nextReady) {
            task->queued = false;
        }

        first = nullptr;
        last = nullptr;
    }

    // A cancel makes the tasks after it ready, which the closed queue refuses to the store, so the next task of the list is read first.
    while (waiting != nullptr) {
        ScheduledTask* const next = std::exchange(waiting->nextReady, nullptr);
        waiting->previousReady = nullptr;
        static_cast<void>(waiting->cancel());
        waiting->release();
        waiting = next;
    }
}

void ReadyQueue::runNext() {
    ScheduledTask* task = nullptr;
    bool postsRunner = false;
    {
        const std::scoped_lock lock(mutex);
        task = popFront();
        postsRunner = first != nullptr;
        runnerWaiting = postsRunner;
    }

    if (postsRunner) {
        postRunner();
    }

    if (task != nullptr) {
        task->runQueued();
    }
}

// The runner only names its queue, which keeps it small enough for the inline room of every standard function, so posting allocates nothing.
void ReadyQueue::postRunner() {
    varn::runtime::Scheduler& scheduler = jobs.getScheduler();
    varn::runtime::TaskPool& target = pool == JobSystem::Pool::Io ? scheduler.ioPool() : scheduler.taskPool();

    try {
        if (jobs.executor.isPresent()) {
            postTurn();
        } else {
            target.post([this] { runNext(); });
        }
    } catch (...) {
        {
            const std::scoped_lock lock(mutex);
            runnerWaiting = false;
        }

        jobs.reportFailure(std::current_exception());
    }
}

void ReadyQueue::waitForTurns() noexcept {
    std::unique_lock lock(mutex);
    turnsEnded.wait(lock, [this] { return turns == 0; });
}

// The turn only names its queue, so posting it allocates nothing of the job system, and a post that fails takes no turn.
void ReadyQueue::postTurn() {
    {
        const std::scoped_lock lock(mutex);
        ++turns;
    }

    const JobsClient::Pool target = pool == JobSystem::Pool::Io ? JobsClient::Pool::Io : JobsClient::Pool::Task;
    try {
        jobs.executor.post(target, {.invoke = &ReadyQueue::invokeTurn, .user = this, .release = &ReadyQueue::releaseTurn});
    } catch (...) {
        endTurn();
        throw;
    }
}

void ReadyQueue::takeTurn() noexcept {
    try {
        runNext();
    } catch (...) {
        jobs.reportFailure(std::current_exception());
    }
}

// The count drops and the waiter hears it under the lock, since a stop that finds no turn left destroys the queue at once.
void ReadyQueue::endTurn() noexcept {
    const std::scoped_lock lock(mutex);
    --turns;
    turnsEnded.notify_all();
}

// A turn hands its failure to the frame thread itself, so the executor that ran it hears of none.
HaylenResult ReadyQueue::invokeTurn(void* user, const HaylenStruct*, HaylenError* error) noexcept {
    return ContractCallback::run(error, [user]() noexcept { static_cast<ReadyQueue*>(user)->takeTurn(); });
}

void ReadyQueue::releaseTurn(void* user) noexcept {
    ContractGuard::call([user]() noexcept { static_cast<ReadyQueue*>(user)->endTurn(); });
}

ScheduledTask* ReadyQueue::popFront() noexcept {
    ScheduledTask* const task = first;
    if (task != nullptr) {
        unlink(*task);
    }

    return task;
}

void ReadyQueue::unlink(ScheduledTask& task) noexcept {
    if (task.previousReady != nullptr) {
        task.previousReady->nextReady = task.nextReady;
    } else {
        first = task.nextReady;
    }

    if (task.nextReady != nullptr) {
        task.nextReady->previousReady = task.previousReady;
    } else {
        last = task.previousReady;
    }

    task.previousReady = nullptr;
    task.nextReady = nullptr;
    task.queued = false;
}

} // namespace haylen::core
