#include <gtest/gtest.h>

#include <future>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>

#include "gpu/PipelineCompiles.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/SerialQueue.hpp"

namespace haylen::gpu {

class PipelineCompilesTest : public testing::Test {
  protected:
    using Compiles = PipelineCompiles<int, std::shared_ptr<int>>;

    // What landed so far, under the subject of each compilation.
    std::map<int, Compiles::Compiled> landed;

    void land(Compiles& compiles) {
        compiles.land([this](Compiles::Compiled& compiled) { landed.emplace(compiled.subject, compiled); });
    }
};

TEST_F(PipelineCompilesTest, LandsEachCompilationWithItsStateOrTheSentenceOfItsFailure) {
    core::JobSystem jobs([](const std::string& error) { ADD_FAILURE() << error; });
    core::SerialQueue queue(jobs, core::JobSystem::Pool::Task);
    Compiles compiles;
    compiles.start(queue, 1, [] { return std::make_shared<int>(10); });
    compiles.start(queue, 2, []() -> std::shared_ptr<int> { throw std::runtime_error("The driver refused the pipeline."); });
    EXPECT_FALSE(queue.drain());

    EXPECT_TRUE(landed.empty());
    land(compiles);
    ASSERT_EQ(landed.size(), 2U);
    ASSERT_TRUE(landed.at(1).state);
    EXPECT_EQ(**landed.at(1).state, 10);
    EXPECT_FALSE(landed.at(2).state);
    EXPECT_EQ(landed.at(2).error, "The driver refused the pipeline.");
}

// An engine that stops cancels the compilations that its queue did not start, which the device then takes as pipelines that never compiled.
TEST_F(PipelineCompilesTest, LandsTheCompilationsThatAStoppedQueueNeverStartedWithoutAStateOrAnError) {
    Compiles compiles;
    {
        core::JobSystem jobs([](const std::string& error) { ADD_FAILURE() << error; });
        core::SerialQueue queue(jobs, core::JobSystem::Pool::Task);
        jobs.stop();
        compiles.start(queue, 1, [] { return std::make_shared<int>(10); });
    }

    land(compiles);
    ASSERT_EQ(landed.size(), 1U);
    EXPECT_FALSE(landed.at(1).state);
    EXPECT_TRUE(landed.at(1).error.empty());
}

// The device ends while a compilation runs on a worker, so the close waits for that one, whose state still lands, and a compilation that comes after it never runs.
TEST_F(PipelineCompilesTest, ClosesOnceTheRunningCompilationEndedAndStartsNoOther) {
    core::JobSystem jobs([](const std::string& error) { ADD_FAILURE() << error; });
    core::SerialQueue queue(jobs, core::JobSystem::Pool::Task);
    Compiles compiles;
    std::promise<void> running;
    std::promise<void> release;
    // clang-format off
    compiles.start(queue, 1, [&running, released = release.get_future()] {
        running.set_value();
        released.wait();
        return std::make_shared<int>(10);
    });
    // clang-format on

    running.get_future().wait();
    std::future<void> closing = std::async(std::launch::async, [&compiles] { compiles.close(); });
    release.set_value();
    closing.wait();
    land(compiles);
    ASSERT_EQ(landed.size(), 1U);
    EXPECT_TRUE(landed.at(1).state);

    bool started = false;
    // clang-format off
    compiles.start(queue, 2, [&started] {
        started = true;
        return std::make_shared<int>(20);
    });
    // clang-format on
    EXPECT_FALSE(queue.drain());
    land(compiles);
    ASSERT_EQ(landed.size(), 2U);
    EXPECT_FALSE(landed.at(2).state);
    EXPECT_FALSE(started);
}

// A device ends right after the close, so nothing that a compilation holds of it, such as a root signature, lives on in the queue: neither of the one that ran, nor of the one behind it, whose turn comes only later.
TEST_F(PipelineCompilesTest, HoldsNothingOfTheDeviceOnceItClosed) {
    core::JobSystem jobs([](const std::string& error) { ADD_FAILURE() << error; });
    core::SerialQueue queue(jobs, core::JobSystem::Pool::Task);
    const auto held = std::make_shared<int>(1);
    std::promise<void> running;
    std::promise<void> release;
    std::promise<void> leave;
    {
        Compiles compiles;
        // clang-format off
        compiles.start(queue, 1, [&running, released = release.get_future(), held] {
            running.set_value();
            released.wait();
            return std::make_shared<int>(*held);
        });
        queue.post([left = leave.get_future()] { left.wait(); });
        compiles.start(queue, 2, [held] { return std::make_shared<int>(*held); });
        // clang-format on

        running.get_future().wait();
        std::future<void> closing = std::async(std::launch::async, [&compiles] { compiles.close(); });
        release.set_value();
        closing.wait();
        EXPECT_EQ(held.use_count(), 1);
    }

    leave.set_value();
    EXPECT_FALSE(queue.drain());
}

} // namespace haylen::gpu
