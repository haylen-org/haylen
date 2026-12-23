#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

#include <gtest/gtest.h>

#include "haylen/3d/graphics/DynamicResolution3D.hpp"

namespace haylen::graphics3d {

class DynamicResolution3DTest : public ::testing::Test {
  protected:
    // A GPU whose frames take a time of their own, such as shadows, and a time that grows with the pixels, and that tells the time of a frame three frames after it drew.
    struct Gpu {
        double fixed = 0.0;
        double pixels = 0.0;
        std::vector<double> times{};

        void draw(DynamicResolution3D& resolution, int frames) {
            for (int frame = 0; frame < frames; ++frame) {
                const double scale = resolution.getScale();
                times.push_back(fixed + (pixels * scale * scale));
                if (times.size() > kLate) {
                    resolution.addFrame({.seconds = times[times.size() - 1 - kLate], .frame = times.size() - kLate}, kInterval);
                }
            }
        }

        [[nodiscard]] double getTime(const DynamicResolution3D& resolution) const {
            return fixed + (pixels * resolution.getScale() * resolution.getScale());
        }
    };

    static constexpr std::size_t kLate = 3;
    static constexpr double kInterval = 0.02;
};

TEST_F(DynamicResolution3DTest, SettlesUnderItsBudgetAndComesBackOnceTheLoadLeaves) {
    DynamicResolution3D resolution;
    resolution.start({.budget = 0.010F, .minimum = 0.4F});
    Gpu gpu{.fixed = 0.002, .pixels = 0.014};
    gpu.draw(resolution, 40);
    EXPECT_LE(gpu.getTime(resolution), 0.010);

    // The scale climbs to the largest one with room and then holds still, so the images of the views are not made over and over.
    gpu.draw(resolution, 400);
    const float settled = resolution.getScale();
    EXPECT_GT(gpu.getTime(resolution), 0.007);
    for (int frame = 0; frame < 400; ++frame) {
        gpu.draw(resolution, 1);
        ASSERT_EQ(resolution.getScale(), settled);
    }

    gpu.pixels = 0.004;
    gpu.draw(resolution, 1000);
    EXPECT_EQ(resolution.getScale(), 1.0F);
}

TEST_F(DynamicResolution3DTest, KeepsItsScaleThroughASpikeAndStopsAtItsMinimum) {
    DynamicResolution3D resolution;
    resolution.start({.minimum = 0.4F});
    for (std::uint64_t frame = 1; frame <= 60; ++frame) {
        resolution.addFrame({.seconds = frame % 3 == 0 ? 0.010 : 0.060, .frame = frame}, kInterval);
    }
    EXPECT_EQ(resolution.getScale(), 1.0F);

    // A spike that stays the last time of the GPU for several frames of the app is one slow frame.
    for (int repeated = 0; repeated < 10; ++repeated) {
        resolution.addFrame({.seconds = 0.060, .frame = 61}, kInterval);
    }
    EXPECT_EQ(resolution.getScale(), 1.0F);

    // Without a budget of its own, a frame may take nine tenths of the time between two frames.
    Gpu fitting{.pixels = 0.0175};
    fitting.draw(resolution, 100);
    EXPECT_EQ(resolution.getScale(), 1.0F);

    Gpu heavy{.fixed = 0.05, .pixels = 0.05};
    heavy.draw(resolution, 200);
    EXPECT_EQ(resolution.getScale(), 0.4F);

    resolution.stop();
    EXPECT_EQ(resolution.getScale(), 1.0F);
}

TEST_F(DynamicResolution3DTest, RefusesOptionsThatNoFrameFollows) {
    DynamicResolution3D resolution;
    for (const DynamicResolution3D::Options& options : {DynamicResolution3D::Options{.budget = 0.0F}, {.budget = std::numeric_limits<float>::infinity()}, {.minimum = 0.2F}, {.minimum = 1.5F}, {.minimum = std::numeric_limits<float>::quiet_NaN()}}) {
        EXPECT_THROW(resolution.start(options), std::invalid_argument);
    }
    EXPECT_FALSE(resolution.getOptions());
}

} // namespace haylen::graphics3d
