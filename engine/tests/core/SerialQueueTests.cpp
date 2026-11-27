#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <cstddef>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/SerialQueue.hpp"
#include "haylen/core/TaskHandle.hpp"
#include "support/SchedulerPump.hpp"

namespace haylen::core {

// Work that several threads post runs one at a time and in the order each thread posted it.
TEST(SerialQueueTest, RunsWorkOneAtATimeInTheOrderItWasPosted) {
    JobSystem jobs([](const std::string& message) { FAIL() << message; });
    SerialQueue queue(jobs, JobSystem::Pool::Io);

    constexpr int kThreads = 4;
    constexpr int kPosts = 200;
    std::atomic<int> running{0};
    std::atomic<bool> overlapped{false};
    std::vector<int> order;

    // clang-format off
    const auto poster = [&](int thread) {
        for (int post = 0; post < kPosts; ++post) {
            queue.post([&, thread, post] {
                if (running.fetch_add(1) != 0) {
                    overlapped = true;
                }

                order.push_back(thread * kPosts + post);
                running.fetch_sub(1);
            });
        }
    };
    // clang-format on

    std::vector<std::thread> threads;
    for (int thread = 0; thread < kThreads; ++thread) {
        threads.emplace_back(poster, thread);
    }

    for (std::thread& thread : threads) {
        thread.join();
    }

    EXPECT_EQ(queue.drain(), nullptr);
    EXPECT_FALSE(overlapped);
    ASSERT_EQ(order.size(), static_cast<std::size_t>(kThreads * kPosts));

    std::vector<int> next(kThreads, 0);
    for (const int value : order) {
        const int thread = value / kPosts;
        EXPECT_EQ(value % kPosts, next[static_cast<std::size_t>(thread)]++);
    }
}

// A failure reaches the error handler on the frame thread while the work after it still runs.
TEST(SerialQueueTest, KeepsRunningAfterAFailureThatReachesTheErrorHandler) {
    std::vector<std::string> errors;
    JobSystem jobs([&errors](const std::string& message) { errors.push_back(message); });
    SerialQueue queue(jobs, JobSystem::Pool::Io);

    std::atomic<bool> ran{false};
    queue.post([] { throw std::runtime_error("The operation failed on purpose."); });
    const TaskHandle after = queue.post([&ran] { ran = true; });
    after.wait();
    EXPECT_TRUE(ran);
    ASSERT_TRUE(test::SchedulerPump::pumpUntil(jobs.getScheduler(), [&] { return errors.size() == 1; }));
    EXPECT_EQ(errors.front(), "The operation failed on purpose.");
    EXPECT_EQ(queue.drain(), nullptr);
}

// A drain runs the work that no worker started on the calling thread and hands back a failure that the frame thread did not report yet, as a stop that never polls again needs.
TEST(SerialQueueTest, ADrainRunsWhatWaitsAndReturnsTheFailureNotReportedYet) {
    JobSystem jobs([](const std::string& message) { FAIL() << message; });
    SerialQueue queue(jobs, JobSystem::Pool::Io);

    LifetimeSource owner;
    owner.end();
    std::atomic<int> ran{0};
    queue.post([&ran] { ++ran; });
    queue.post([] { throw std::logic_error("The last save failed."); });
    queue.post([&ran] { ran += 10; }, owner.getLifetime());
    queue.post([&ran] { ++ran; });

    const std::exception_ptr failure = queue.drain();
    EXPECT_EQ(ran.load(), 2);
    ASSERT_NE(failure, nullptr);
    EXPECT_THROW(std::rethrow_exception(failure), std::logic_error);
    jobs.poll(std::chrono::milliseconds(20));
}

} // namespace haylen::core
