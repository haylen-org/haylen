#include <gtest/gtest.h>

#include "haylen/platform/FrameDriverClient.hpp"
#include "runtime/FrameDriverService.hpp"

namespace haylen::platform {

class FrameDriverServiceTest : public ::testing::Test {};

// The offers between two frames of an app that keeps half the refreshes hand their seconds to the frame that plays, so the app advances by the whole time between its frames.
TEST_F(FrameDriverServiceTest, AdvancesAFrameByTheSecondsOfTheOffersSinceTheFrameBefore) {
    FrameDriverService driver;
    driver.setFrameRate(30);
    constexpr double kRefresh = 1.0 / 60.0;

    const FrameDriverClient::Start first = driver.offer(1.0, kRefresh);
    const FrameDriverClient::Start skipped = driver.offer(1.0 + kRefresh, kRefresh);
    const FrameDriverClient::Start second = driver.offer(1.0 + (2.0 * kRefresh), kRefresh);

    EXPECT_TRUE(first.plays);
    EXPECT_DOUBLE_EQ(first.seconds, kRefresh);
    EXPECT_FALSE(skipped.plays);
    EXPECT_TRUE(second.plays);
    EXPECT_DOUBLE_EQ(second.seconds, 2.0 * kRefresh);
}

} // namespace haylen::platform
