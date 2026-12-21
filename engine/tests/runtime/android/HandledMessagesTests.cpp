#include <gtest/gtest.h>

#include "runtime/android/HandledMessages.hpp"

#include <chrono>
#include <cstdint>
#include <future>
#include <limits>

namespace haylen::platform::android {

class AndroidHandledMessagesTest : public testing::Test {
  protected:
    static constexpr std::chrono::seconds kWaitBound{5};

    std::future<void> wait(std::uint64_t sequence) {
        return std::async(std::launch::async, [this, sequence] { messages.waitHandled(sequence); });
    }

    // Whether the thread that waits returns within the bound, which releases it when it does not, so no thread outlives the test.
    bool isReturning(std::future<void>& waiter) {
        if (waiter.wait_for(kWaitBound) == std::future_status::ready) {
            return true;
        }

        messages.take(std::numeric_limits<std::uint64_t>::max());
        messages.markHandled();
        waiter.wait();
        return false;
    }

    HandledMessages messages;
};

TEST_F(AndroidHandledMessagesTest, APassThatTookNothingKeepsWhatEarlierPassesHandled) {
    messages.take(1);
    messages.take(2);
    messages.markHandled();
    messages.markHandled();

    std::future<void> waiter = wait(2);
    EXPECT_TRUE(isReturning(waiter));
}

TEST_F(AndroidHandledMessagesTest, AWaitForAMessageReturnsOnlyOnceTheFrameThreadHandledIt) {
    std::future<void> waiter = wait(3);
    messages.take(3);
    EXPECT_EQ(waiter.wait_for(std::chrono::milliseconds(50)), std::future_status::timeout);

    messages.markHandled();
    EXPECT_TRUE(isReturning(waiter));
}

} // namespace haylen::platform::android
