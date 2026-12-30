#include "graphics/PipelineQueues.hpp"

#include "haylen/core/JobSystem.hpp"

namespace haylen::graphics {

PipelineQueues::PipelineQueues(core::JobSystem& workers) : jobs(workers) {
    setCount(1);
}

// A queue that a smaller count leaves out still finishes what it holds.
void PipelineQueues::setCount(std::size_t count) {
    used = std::max<std::size_t>(count, 1);
    while (queues.size() < used) {
        queues.push_back(std::make_unique<core::SerialQueue>(jobs, core::JobSystem::Pool::Task));
    }
}

core::SerialQueue& PipelineQueues::getNext() noexcept {
    const std::size_t turn = (last + 1) % used;
    last = turn;
    for (std::size_t index = 0; index < used; ++index) {
        const std::size_t free = (turn + index) % used;
        if (queues[free]->isIdle()) {
            last = free;
            break;
        }
    }

    return *queues[last];
}

std::vector<std::exception_ptr> PipelineQueues::drain() {
    std::vector<std::exception_ptr> failures;
    failures.reserve(queues.size());
    for (const std::unique_ptr<core::SerialQueue>& queue : queues) {
        failures.push_back(queue->drain());
    }

    return failures;
}

} // namespace haylen::graphics
