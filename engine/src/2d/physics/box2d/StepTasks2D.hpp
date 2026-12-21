#pragma once

#include <box2d/box2d.h>

#include <memory>
#include <vector>

#include "haylen/core/TaskHandle.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::physics2d::box2d {

// Runs the tasks of a Box2D step on the job system. Box2D splits its work into one task per worker itself, so each task goes to the pool whole, and the stepping thread finishes a task by waiting for its handle, which runs it there when no worker took it yet, so a step never waits behind other work queued on the pool. Waking workers costs more than a small step saves, so the tasks of a step of a small world never go to the pool, and the stepping thread runs them when it finishes them. They never run inside the call that enqueues them, because the solver tasks of the workers wait for the one the stepping thread runs.
class StepTasks2D final {
  public:
    explicit StepTasks2D(core::JobSystem& jobSystem) noexcept;

    StepTasks2D(const StepTasks2D&) = delete;
    StepTasks2D& operator=(const StepTasks2D&) = delete;

    // Decides before a step whether its tasks go to the workers.
    void setParallel(bool value) noexcept {
        parallel = value;
    }

    static void* enqueue(b2TaskCallbackFcn* callback, void* taskContext, void* userContext);
    static void finish(void* userTask, void* userContext);

  private:
    // A task of a step, whose record serves the next steps again once it finished, so a step allocates no task once the first ones exist.
    struct Task {
        b2TaskCallbackFcn* callback = nullptr;
        void* context = nullptr;
        core::TaskHandle handle;
    };

    [[nodiscard]] std::unique_ptr<Task> takeTask();

    core::JobSystem& jobs;
    bool parallel = false;

    // Box2D enqueues and finishes every task on the stepping thread, so only that thread touches these lists.
    std::vector<std::unique_ptr<Task>> running;
    std::vector<std::unique_ptr<Task>> idle;
};

} // namespace haylen::physics2d::box2d
