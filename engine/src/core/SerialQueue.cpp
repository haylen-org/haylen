#include "haylen/core/SerialQueue.hpp"

namespace haylen::core {

std::exception_ptr SerialQueue::drain() {
    TaskHandle waited;
    {
        const std::scoped_lock lock(appending);
        waited = last;
    }

    waited.wait();
    return shared->take();
}

bool SerialQueue::isIdle() const noexcept {
    const std::scoped_lock lock(appending);
    return last.isDone();
}

void SerialQueue::Failures::keep(const std::shared_ptr<Failures>& failures, JobSystem& jobs, std::exception_ptr failure) {
    {
        const std::scoped_lock lock(failures->mutex);
        failures->kept.push_back(std::move(failure));
    }

    // clang-format off
    jobs.postToFrame([failures] {
        if (const std::exception_ptr oldest = failures->take()) {
            std::rethrow_exception(oldest);
        }
    });
    // clang-format on
}

std::exception_ptr SerialQueue::Failures::take() {
    const std::scoped_lock lock(mutex);
    if (kept.empty()) {
        return nullptr;
    }

    std::exception_ptr oldest = std::move(kept.front());
    kept.erase(kept.begin());
    return oldest;
}

} // namespace haylen::core
