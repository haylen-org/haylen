#include <gtest/gtest.h>

#include <chrono>

#include "gpu/metal/DrawableWaits.hpp"
#include "gpu/metal/WindowLayer.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::gpu::metal {

// Late drawables tell of a layer whose drawables the system keeps only while nothing else holds them, a long stop of the process counts as one wait, and one drawable in time shows that the layer works.
TEST(DrawableWaitsTest, FindsALayerThatHoldsItsDrawablesBack) {
    using namespace std::chrono_literals;
    const auto most = static_cast<int>(gpu::Device::kSilenceLimit / WindowLayer::kLimit);
    DrawableWaits waits;
    for (int frame = 0; frame < 3 * most; ++frame) {
        waits.count(1s, false);
    }

    EXPECT_FALSE(waits.isWithheld());
    for (int frame = 0; frame < most; ++frame) {
        waits.count(frame == 0 ? std::chrono::steady_clock::duration(1h) : std::chrono::steady_clock::duration(1s), true);
        EXPECT_FALSE(waits.isWithheld()) << frame;
    }

    waits.count(1s, true);
    EXPECT_TRUE(waits.isWithheld());
    waits.count(3ms, true);
    EXPECT_FALSE(waits.isWithheld());
}

} // namespace haylen::gpu::metal
