#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <memory>
#include <thread>

#include <CoreFoundation/CoreFoundation.h>
#include <dispatch/dispatch.h>

#include "runtime/headless/SystemEvents.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::platform::headless {

class HeadlessSystemEventsTest : public ::testing::Test {
  protected:
    // What the tasks of the main queue ran, which outlives a test that ends before one of them.
    struct Record {
        std::atomic<int> tasks = 0;
        std::atomic<bool> onMainThread = true;
    };

    // Sends a task to the main queue from a thread of its own, as an SDK answers a request of the network.
    static void answerFromAnotherThread(const std::shared_ptr<Record>& record) {
        // clang-format off
        std::thread([record] {
            dispatch_async(dispatch_get_main_queue(), ^{
                ++record->tasks;
                record->onMainThread = CFRunLoopGetCurrent() == CFRunLoopGetMain();
            });
        }).join();
        // clang-format on
    }
};

// A program without a window has no event loop of the system, so an SDK that answers on the main queue would wait for good.
TEST_F(HeadlessSystemEventsTest, RunTheTasksOfTheMainQueueWithTheNextFrame) {
    test::EngineFixture fixture({});
    const auto record = std::make_shared<Record>();

    answerFromAnotherThread(record);
    answerFromAnotherThread(record);
    ASSERT_EQ(record->tasks, 0);
    static_cast<void>(fixture.device().refresh());

    EXPECT_EQ(record->tasks, 2);
    EXPECT_TRUE(record->onMainThread);
}

// A task that waits for another one of the main queue, such as the steps of a sign-in, gets its answer in a later frame, and no frame waits for it.
TEST_F(HeadlessSystemEventsTest, RunATaskThatAnotherTaskSent) {
    const auto record = std::make_shared<Record>();
    // clang-format off
    dispatch_async(dispatch_get_main_queue(), ^{
        ++record->tasks;
        answerFromAnotherThread(record);
    });
    // clang-format on

    // The system wakes the main queue again between two frames, so the frames follow each other as those of a display do, up to two seconds.
    for (int frame = 0; frame < 120 && record->tasks < 2; ++frame) {
        SystemEvents::deliver();
        std::this_thread::sleep_for(std::chrono::microseconds(16667));
    }

    EXPECT_EQ(record->tasks, 2);
}

} // namespace haylen::platform::headless
