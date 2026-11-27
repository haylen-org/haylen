#pragma once

#include <atomic>
#include <cstddef>
#include <memory>
#include <mutex>
#include <vector>

#include "core/ScheduledTask.hpp"

namespace haylen::core {

// Lends the records of the tasks that a job system schedules and takes them back once their last reference leaves. Records come in chunks that the store keeps for its whole life, so a job system that warmed up allocates nothing for a task. The store lives while the job system or any record it lent does, so a handle may outlive its job system.
class TaskStore final {
  public:
    TaskStore() = default;

    TaskStore(const TaskStore&) = delete;
    TaskStore& operator=(const TaskStore&) = delete;

    [[nodiscard]] ScheduledTask& take();
    void giveBack(ScheduledTask& task) noexcept;

    // Keeps a ready task that a job system that stopped refuses to hand to a pool, with the reference that its pool job would have held, which the next sweep cancels and lets go of.
    void refuse(ScheduledTask& task) noexcept;

    // Cancels every ready task that no thread took and the tasks that become ready behind them, until no such task is left.
    void cancelReady();

    // Lets go of the references of the pool jobs that never ran, once no worker runs anymore.
    void releasePosted();

  private:
    static constexpr std::size_t kChunkTasks = 64;

    // Lists every record in use, each with a reference that the caller lets go of, and skips a record whose last reference already left, which is on its way back.
    [[nodiscard]] ScheduledTask* collect();

    // Cancels the tasks that a stopped job system refused, which may refuse more, until none is left.
    void cancelRefused();

    std::mutex mutex;
    std::vector<std::unique_ptr<ScheduledTask[]>> chunks;
    std::vector<ScheduledTask*> unused;
    std::atomic<ScheduledTask*> refused = nullptr;
};

} // namespace haylen::core
