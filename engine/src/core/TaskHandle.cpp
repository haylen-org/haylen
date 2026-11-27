#include "haylen/core/TaskHandle.hpp"

#include <utility>

#include "core/ScheduledTask.hpp"

namespace haylen::core {

TaskHandle::TaskHandle(ScheduledTask* value) noexcept : task(value) {
    if (task != nullptr) {
        task->retain();
    }
}

TaskHandle::~TaskHandle() {
    if (task != nullptr) {
        task->release();
    }
}

TaskHandle::TaskHandle(const TaskHandle& other) noexcept : TaskHandle(other.task) {}

TaskHandle& TaskHandle::operator=(const TaskHandle& other) noexcept {
    if (this != &other) {
        TaskHandle copy(other);
        std::swap(task, copy.task);
    }

    return *this;
}

TaskHandle::TaskHandle(TaskHandle&& other) noexcept : task(std::exchange(other.task, nullptr)) {}

TaskHandle& TaskHandle::operator=(TaskHandle&& other) noexcept {
    if (this != &other) {
        TaskHandle moved(std::move(other));
        std::swap(task, moved.task);
    }

    return *this;
}

TaskHandle::State TaskHandle::getState() const noexcept {
    return task != nullptr ? task->getState() : State::Done;
}

bool TaskHandle::isDone() const noexcept {
    return ScheduledTask::isFinal(getState());
}

void TaskHandle::wait() const {
    if (task != nullptr) {
        task->wait();
    }
}

} // namespace haylen::core
