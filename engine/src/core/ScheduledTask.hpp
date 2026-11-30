#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <span>
#include <vector>

#include "haylen/core/InplaceFunction.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/TaskHandle.hpp"

namespace haylen::core {

class TaskStore;

// The record of a task that the job system schedules: its work, its owner, its state, the tasks it runs after and the tasks that run after it. A task waits until the tasks it runs after finished, is ready, runs once a thread claims it and finishes, and only a ready task is ever cancelled. A record comes from a `TaskStore` and goes back to it once the last of its references leaves: the one of the job system until the task finishes, the ones of its handles, the one of the ready queue of its pool while it waits there or a runner of that queue holds it, and the ones of the tasks that run after it until they finish.
class ScheduledTask final {
  public:
    using State = TaskHandle::State;

    ScheduledTask() = default;

    ScheduledTask(const ScheduledTask&) = delete;
    ScheduledTask& operator=(const ScheduledTask&) = delete;

    // Fills a record that the store handed out with the reference of the job system, which the task holds until it finishes.
    void prepare(JobSystem& owningJobs, InplaceFunction<void()> function, Lifetime lifetime, JobSystem::Pool target, std::shared_ptr<TaskStore> owningStore);

    // Makes the task run after every task of the list that did not finish yet.
    void addDependencies(std::span<const TaskHandle> dependencies);

    // Ends the setup, which makes the task ready at once when every task it runs after already finished.
    void submit();

    // Cancels a task that a job system that stopped refuses before it named any task to run after.
    void refuse();

    void retain() noexcept;
    void release() noexcept;

    [[nodiscard]] State getState() const noexcept {
        return state.load(std::memory_order_acquire);
    }

    [[nodiscard]] JobSystem::Pool getPool() const noexcept {
        return pool;
    }

    [[nodiscard]] static bool isFinal(State value) noexcept {
        return value == State::Done || value == State::Cancelled || value == State::Failed;
    }

    // Runs the task that a runner took from the ready queue with the reference of the queue, unless a waiter claimed it first, and lets go of that reference.
    void runQueued();

    // Cancels a ready task that no thread took and finishes it, and answers whether it did.
    bool cancel();

    // Waits until the task finished, running it and the tasks it waits for on the calling thread when no worker started them.
    void wait();

  private:
    friend class ReadyQueue;
    friend class TaskStore;

    // The dependencies that every record keeps room for from the start, so a task that runs after that many tasks allocates nothing.
    static constexpr std::size_t kReservedEdges = 4;

    // One task that this one runs after, whose list of dependents holds the edge until it finishes.
    struct Edge {
        ScheduledTask* dependent = nullptr;
        ScheduledTask* dependency = nullptr;
        Edge* next = nullptr;
    };

    // Takes the task to run it, which only one thread does, and answers whether it was this one.
    [[nodiscard]] bool claim() noexcept;

    // Takes a reference unless the last one already left, which a record that is on its way back to the store has, and answers whether it did.
    [[nodiscard]] bool tryRetain() noexcept;

    // Runs the work of a claimed task, or cancels it when its owner ended, and finishes it.
    void run();

    // Records the outcome, makes the tasks after it ready once they have nothing else to wait for and lets go of the reference of the job system.
    void finish(State outcome);

    void dependencyFinished();

    // Reads as ready and wakes the threads that wait for it, which the ready queue does under its lock.
    void becomeReady() noexcept;

    // Lets go of the tasks it ran after, so a long chain of tasks never keeps the ones that finished.
    void releaseDependencies() noexcept;

    // Returns a referenced task that this one waits for and that did not finish, or null.
    [[nodiscard]] ScheduledTask* retainUnfinishedDependency();

    JobSystem* jobs = nullptr;
    std::shared_ptr<TaskStore> store;
    InplaceFunction<void()> work;
    Lifetime owner;
    JobSystem::Pool pool = JobSystem::Pool::Task;
    std::atomic<State> state = State::Done;
    std::atomic<std::uint32_t> references = 0;

    // The tasks it still waits for, plus one while the setup runs.
    std::atomic<std::uint32_t> unfinished = 0;

    // Guards the list of dependents, which closes when the task finishes, and the edges of the tasks it runs after, which a waiter walks.
    std::mutex links;
    Edge* dependents = nullptr;
    bool closed = false;
    bool edgesReleased = false;

    // The edges keep their room when the record goes back to the store, so a record that serves again with as many dependencies allocates nothing.
    std::vector<Edge> edges;

    // Whether the store handed the record out, which only the store reads and writes under its lock.
    bool inUse = false;

    // The next record of a list that the store sweeps outside its lock, and of the ready tasks that a job system that stopped handed it.
    ScheduledTask* nextSwept = nullptr;
    ScheduledTask* nextRefused = nullptr;

    // The place of the task in the ready queue of its pool, which only that queue reads and writes under its lock.
    ScheduledTask* previousReady = nullptr;
    ScheduledTask* nextReady = nullptr;
    bool queued = false;
};

} // namespace haylen::core
