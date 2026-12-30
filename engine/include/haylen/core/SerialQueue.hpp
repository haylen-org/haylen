#pragma once

#include <array>
#include <exception>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>

#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/TaskHandle.hpp"

namespace haylen::core {

// Runs work on a pool of the job system one at a time, in the order it was posted, from any thread, so operations on the same files never overlap and reach the disk in order. Each work is a task that runs after the work posted before it finished. A failure of one work does not stop the ones after it, and it reaches the error handler of the job system on the frame thread, or `drain` when that comes first.
class SerialQueue final {
  public:
    SerialQueue(JobSystem& owningJobs, JobSystem::Pool target) noexcept : jobs(owningJobs), pool(target) {}

    SerialQueue(const SerialQueue&) = delete;
    SerialQueue& operator=(const SerialQueue&) = delete;

    // Runs the work once every work posted before it finished, unless the owner ended before it started.
    template <typename Work> TaskHandle post(Work&& work, Lifetime owner = {}) {
        // clang-format off
        auto guarded = [failures = shared, &queueJobs = jobs, work = std::forward<Work>(work)]() mutable {
            try {
                work();
            } catch (...) {
                Failures::keep(failures, queueJobs, std::current_exception());
            }
        };
        // clang-format on

        const std::scoped_lock lock(appending);
        const std::array<TaskHandle, 1> after{last};
        last = jobs.schedule(std::move(guarded), {.after = after, .owner = std::move(owner), .pool = pool});
        return last;
    }

    // Returns once every work posted so far finished, running the ones that no worker started on the calling thread, and returns the first failure that did not reach the error handler yet, so a stop that drains the queue still hears it.
    [[nodiscard]] std::exception_ptr drain();

    // Whether every work posted so far finished, so the next one starts as soon as a worker is free.
    [[nodiscard]] bool isIdle() const noexcept;

  private:
    // The failures that did not reach the error handler yet, which outlive the queue while its work runs.
    class Failures final {
      public:
        // Keeps the failure and asks the frame thread to report the oldest one kept.
        static void keep(const std::shared_ptr<Failures>& failures, JobSystem& jobs, std::exception_ptr failure);

        [[nodiscard]] std::exception_ptr take();

      private:
        std::mutex mutex;
        std::vector<std::exception_ptr> kept;
    };

    JobSystem& jobs;
    JobSystem::Pool pool;
    std::shared_ptr<Failures> shared = std::make_shared<Failures>();

    // Guards the last work, which the next one runs after.
    mutable std::mutex appending;
    TaskHandle last;
};

} // namespace haylen::core
