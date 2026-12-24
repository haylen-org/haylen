#include "2d/physics/box2d/StepTasks2D.hpp"

#include <algorithm>
#include <utility>

#include "haylen/core/JobSystem.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::physics2d::box2d {

StepTasks2D::StepTasks2D(core::JobSystem& jobSystem) noexcept : jobs(jobSystem) {}

std::unique_ptr<StepTasks2D::Task> StepTasks2D::takeTask() {
    if (idle.empty()) {
        return std::make_unique<Task>();
    }

    std::unique_ptr<Task> task = std::move(idle.back());
    idle.pop_back();
    return task;
}

void* StepTasks2D::enqueue(b2TaskCallbackFcn* callback, void* taskContext, void* userContext) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, nullptr, [&]() -> void* {
        auto& self = *static_cast<StepTasks2D*>(userContext);
        std::unique_ptr<Task> task = self.takeTask();
        task->callback = callback;
        task->context = taskContext;
        if (self.parallel) {
            task->handle = self.jobs.schedule([callback, taskContext] { callback(taskContext); });
        }

        return self.running.emplace_back(std::move(task)).get();
    });
    // clang-format on
}

// A task that went to the pool runs here when no worker took it yet, and one that never went runs here at once. The step needs every task, so one that a job system that stopped cancelled runs here too.
void StepTasks2D::finish(void* userTask, void* userContext) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [&] {
        auto& self = *static_cast<StepTasks2D*>(userContext);
        auto* task = static_cast<Task*>(userTask);
        task->handle.wait();
        if (task->handle.isEmpty() || task->handle.getState() == core::TaskHandle::State::Cancelled) {
            task->callback(task->context);
        }

        task->handle = {};

        const auto found = std::ranges::find_if(self.running, [task](const std::unique_ptr<Task>& item) { return item.get() == task; });
        self.idle.push_back(std::move(*found));
        self.running.erase(found);
    });
    // clang-format on
}

} // namespace haylen::physics2d::box2d
