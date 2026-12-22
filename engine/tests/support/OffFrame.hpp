#pragma once

#include <gtest/gtest.h>

#include <chrono>
#include <future>
#include <thread>
#include <utility>

#include "haylen/core/JobSystem.hpp"

namespace haylen::test {

// Runs work that blocks, such as a read of a file of the network, on a thread of its own while the calling thread, which stands for the frame thread, polls the job system that runs its requests. It returns what the work returned and throws what the work threw, and it fails the test when the work outlives its bound, which the timeout of the work itself ends.
class OffFrame final {
  public:
    static constexpr std::chrono::seconds kBound{30};

    template <typename Work> static auto run(core::JobSystem& jobs, Work work) -> decltype(work()) {
        auto result = std::async(std::launch::async, std::move(work));
        const auto deadline = std::chrono::steady_clock::now() + kBound;
        bool late = false;
        while (result.wait_for(std::chrono::milliseconds(0)) != std::future_status::ready) {
            if (!late && std::chrono::steady_clock::now() > deadline) {
                late = true;
                ADD_FAILURE() << "The work off the frame thread did not end within 30 seconds.";
            }

            jobs.poll(std::chrono::milliseconds(5));
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        return result.get();
    }
};

} // namespace haylen::test
