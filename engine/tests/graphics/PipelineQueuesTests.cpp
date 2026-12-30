#include "graphics/PipelineQueues.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <latch>
#include <string>
#include <thread>

#include "haylen/core/JobSystem.hpp"

namespace haylen::graphics {

TEST(PipelineQueuesTest, CompilesAsManyPipelinesAtOnceAsTheDeviceCarries) {
    constexpr std::uint64_t kGigabyte = 1ULL << 30U;
    EXPECT_EQ(PipelineQueues::countAtOnce(2 * kGigabyte, 8), 1U) << "A device of 2 GB.";
    EXPECT_EQ(PipelineQueues::countAtOnce(4 * kGigabyte, 1), 1U);
    EXPECT_EQ(PipelineQueues::countAtOnce(4 * kGigabyte, 4), 2U);
    EXPECT_EQ(PipelineQueues::countAtOnce(16 * kGigabyte, 32), 4U);
    EXPECT_EQ(PipelineQueues::countAtOnce(0, 8), 4U) << "A system that tells no memory.";
}

// Each of two pipelines waits until the other one compiles too, which they only do side by side, and a third one takes the queue that is free and never waits behind a slow one.
TEST(PipelineQueuesTest, CompilesSideBySideAndTakesTheFreeQueue) {
    core::JobSystem jobs([](const std::string& message) { FAIL() << message; });
    if (jobs.getWorkerCount() < 2) {
        GTEST_SKIP() << "This machine has one processor, so nothing runs side by side on it.";
    }

    PipelineQueues queues(jobs);
    queues.setCount(2);
    std::latch both(2);
    bool together = false;
    // clang-format off
    const auto meet = [&both] {
        both.count_down();
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        while (!both.try_wait() && std::chrono::steady_clock::now() < deadline) {
            std::this_thread::yield();
        }

        return both.try_wait();
    };
    // clang-format on
    core::SerialQueue& first = queues.getNext();
    first.post([&meet, &together] { together = meet(); });
    core::SerialQueue& second = queues.getNext();
    EXPECT_NE(&first, &second);
    second.post([&meet] { static_cast<void>(meet()); });
    for (const std::exception_ptr& failure : queues.drain()) {
        EXPECT_EQ(failure, nullptr);
    }

    EXPECT_TRUE(together);

    std::latch slow(1);
    core::SerialQueue& held = queues.getNext();
    held.post([&slow] { slow.wait(); });
    core::SerialQueue& free = queues.getNext();
    EXPECT_NE(&free, &held);
    EXPECT_EQ(&queues.getNext(), &free);
    slow.count_down();
    static_cast<void>(queues.drain());
}

} // namespace haylen::graphics
