#include "core/ScheduledTask.hpp"

#include <utility>

#include "core/ReadyQueue.hpp"
#include "core/TaskStore.hpp"

namespace haylen::core {

void ScheduledTask::prepare(JobSystem& owningJobs, InplaceFunction<void()> function, Lifetime lifetime, JobSystem::Pool target, std::shared_ptr<TaskStore> owningStore) {
    jobs = &owningJobs;
    store = std::move(owningStore);
    work = std::move(function);
    owner = std::move(lifetime);
    pool = target;
    references.store(1, std::memory_order_relaxed);
    unfinished.store(1, std::memory_order_relaxed);
    dependents = nullptr;
    closed = false;
    edgesReleased = false;
    edges.clear();
    state.store(State::Waiting, std::memory_order_release);
}

// The edges stay where the reserved room put them, since the lists of the dependencies point at them until they finish.
void ScheduledTask::addDependencies(std::span<const TaskHandle> dependencies) {
    edges.reserve(dependencies.size());

    for (const TaskHandle& handle : dependencies) {
        ScheduledTask* dependency = handle.task;
        if (dependency == nullptr || dependency == this) {
            continue;
        }

        const std::scoped_lock lock(dependency->links);
        if (dependency->closed) {
            continue;
        }

        dependency->retain();
        unfinished.fetch_add(1, std::memory_order_relaxed);
        Edge& edge = edges.emplace_back(Edge{.dependent = this, .dependency = dependency, .next = dependency->dependents});
        dependency->dependents = &edge;
    }
}

void ScheduledTask::submit() {
    dependencyFinished();
}

void ScheduledTask::refuse() {
    state.store(State::Cancelled, std::memory_order_release);
    finish(State::Cancelled);
}

void ScheduledTask::retain() noexcept {
    references.fetch_add(1, std::memory_order_relaxed);
}

void ScheduledTask::release() noexcept {
    if (references.fetch_sub(1, std::memory_order_acq_rel) != 1) {
        return;
    }

    // The store may go with the last record it lends, so it is held until the record is back in it.
    jobs = nullptr;
    edges.clear();
    const std::shared_ptr<TaskStore> owningStore = std::move(store);
    owningStore->giveBack(*this);
}

void ScheduledTask::runQueued() {
    if (claim()) {
        run();
    }

    release();
}

bool ScheduledTask::cancel() {
    State expected = State::Ready;
    if (!state.compare_exchange_strong(expected, State::Cancelled, std::memory_order_acq_rel)) {
        return false;
    }

    finish(State::Cancelled);
    return true;
}

// A waiter that finds the task ready takes it out of the ready queue and runs it, so its record never waits for a worker to go back to the store. One that finds it waiting goes down to a task it waits for, holding a reference of each task it reaches, and one that finds a task running sleeps until that task finishes, and then looks again from the start.
void ScheduledTask::wait() {
    while (!isFinal(getState())) {
        retain();
        ScheduledTask* current = this;

        for (;;) {
            const State seen = current->getState();
            if (seen == State::Ready) {
                if (current->claim()) {
                    current->jobs->getReadyQueue(current->pool).remove(*current);
                    current->run();
                }

                break;
            }

            if (seen == State::Running) {
                current->state.wait(State::Running, std::memory_order_acquire);
                break;
            }

            if (seen != State::Waiting) {
                break;
            }

            ScheduledTask* next = current->retainUnfinishedDependency();
            if (next == nullptr) {
                current->state.wait(State::Waiting, std::memory_order_acquire);
                break;
            }

            current->release();
            current = next;
        }

        current->release();
    }
}

bool ScheduledTask::tryRetain() noexcept {
    std::uint32_t count = references.load(std::memory_order_relaxed);
    while (count != 0) {
        if (references.compare_exchange_weak(count, count + 1, std::memory_order_acq_rel)) {
            return true;
        }
    }

    return false;
}

bool ScheduledTask::claim() noexcept {
    State expected = State::Ready;
    return state.compare_exchange_strong(expected, State::Running, std::memory_order_acq_rel);
}

void ScheduledTask::run() {
    State outcome = State::Cancelled;
    if (!owner.isEnded()) {
        outcome = jobs->execute(work, pool) ? State::Done : State::Failed;
    }

    finish(outcome);
}

void ScheduledTask::finish(State outcome) {
    work.reset();
    owner = {};
    releaseDependencies();

    Edge* waiting = nullptr;
    {
        const std::scoped_lock lock(links);
        closed = true;
        waiting = std::exchange(dependents, nullptr);
    }

    state.store(outcome, std::memory_order_release);
    state.notify_all();

    // A dependent may run and go back to the store as soon as it hears, so the next edge is read first.
    while (waiting != nullptr) {
        Edge* const next = waiting->next;
        waiting->dependent->dependencyFinished();
        waiting = next;
    }

    release();
}

// A waiter may run a task the moment it reads as ready and let go of the reference of the job system, so the ready queue takes its own reference first, which keeps the task alive while this thread hands it to the queue.
void ScheduledTask::dependencyFinished() {
    if (unfinished.fetch_sub(1, std::memory_order_acq_rel) != 1) {
        return;
    }

    retain();
    jobs->post(*this);
}

void ScheduledTask::becomeReady() noexcept {
    state.store(State::Ready, std::memory_order_release);
    state.notify_all();
}

void ScheduledTask::releaseDependencies() noexcept {
    {
        const std::scoped_lock lock(links);
        if (edgesReleased) {
            return;
        }

        edgesReleased = true;
    }

    for (const Edge& edge : edges) {
        edge.dependency->release();
    }
}

ScheduledTask* ScheduledTask::retainUnfinishedDependency() {
    const std::scoped_lock lock(links);
    if (edgesReleased) {
        return nullptr;
    }

    for (const Edge& edge : edges) {
        if (!isFinal(edge.dependency->getState())) {
            edge.dependency->retain();
            return edge.dependency;
        }
    }

    return nullptr;
}

} // namespace haylen::core
