#pragma once

#include <cstdint>

namespace haylen::core {

class ScheduledTask;

// A handle to a task that `JobSystem::schedule` runs on a worker pool, which other tasks name to run after it and which any thread waits for. Copying a handle counts a reference and allocates nothing, and a handle may outlive its job system. A handle made empty names no task and reads as done.
class TaskHandle final {
  public:
    // A task waits for the tasks it runs after, is ready once they all finished, runs, and ends done, cancelled when its owner ended or the job system stopped before it started, or failed when it threw.
    enum class State : std::uint8_t {
        Waiting,
        Ready,
        Running,
        Done,
        Cancelled,
        Failed,
    };

    TaskHandle() noexcept = default;
    ~TaskHandle();

    TaskHandle(const TaskHandle& other) noexcept;
    TaskHandle& operator=(const TaskHandle& other) noexcept;
    TaskHandle(TaskHandle&& other) noexcept;
    TaskHandle& operator=(TaskHandle&& other) noexcept;

    [[nodiscard]] State getState() const noexcept;

    // Whether the task finished in any way, done, cancelled or failed.
    [[nodiscard]] bool isDone() const noexcept;

    [[nodiscard]] bool isEmpty() const noexcept {
        return task == nullptr;
    }

    // Returns once the task finished. The calling thread runs the task itself when no worker started it yet, and first the tasks it runs after that no worker started, so a wait never waits behind other work queued on a pool and works where the platform runs no worker.
    void wait() const;

  private:
    friend class JobSystem;
    friend class ScheduledTask;

    // Takes a reference of the task.
    explicit TaskHandle(ScheduledTask* value) noexcept;

    ScheduledTask* task = nullptr;
};

} // namespace haylen::core
