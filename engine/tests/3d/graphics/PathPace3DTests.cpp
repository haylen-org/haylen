#include <algorithm>
#include <cstddef>
#include <vector>

#include <gtest/gtest.h>

#include "3d/graphics/PathPace3D.hpp"

namespace haylen::graphics3d {

class PathPace3DTest : public ::testing::Test {
  protected:
    // Plays frames on a GPU that takes the seconds for each path besides a time of its own and that tells the time of a frame three frames after it drew. Returns the times of the frames.
    static std::vector<double> play(PathPace3D& pace, double fixed, double each, int frames) {
        std::vector<double> times;
        for (int frame = 0; frame < frames; ++frame) {
            times.push_back(fixed + (each * pace.getPaths()));
            if (times.size() > kLate) {
                pace.addFrame(gpu::Device::GpuFrameTime{.seconds = times[times.size() - 1 - kLate], .frame = times.size() - kLate}, 0.0, kBudget);
            }
        }

        return times;
    }

    static constexpr std::size_t kLate = 3;
    static constexpr double kBudget = 0.02;
};

// The first frame stays far from the time after which a driver gives up on a slow GPU, and a fast one gets work for most of its budget, though its times come frames late.
TEST_F(PathPace3DTest, FillsTheBudgetOfTheGpuAndHardlyPassesIt) {
    for (const double each : {1e-6, 1e-7, 1e-8}) {
        PathPace3D pace;
        const std::vector<double> times = play(pace, 0.002, each, 400);
        EXPECT_LT(times.front(), kBudget) << each;
        EXPECT_LT(*std::ranges::max_element(times), kBudget * 1.3) << each;
        EXPECT_GT(*std::min_element(times.end() - 50, times.end()), kBudget * 0.4) << each;
    }
}

// A device without the time of its GPU follows the time between two frames, which a display that waits for its refresh rounds up.
TEST_F(PathPace3DTest, FollowsTheTimeBetweenFramesWithoutATimeOfTheGpu) {
    PathPace3D pace;
    for (int frame = 0; frame < 100; ++frame) {
        pace.addFrame({}, kBudget, kBudget);
    }

    const int most = pace.getPaths();
    EXPECT_GT(most, PathPace3D::kFirstPaths * 8);

    // An app whose own work holds every frame up still gets its image.
    for (int frame = 0; frame < 200; ++frame) {
        pace.addFrame({}, kBudget * 3.0, kBudget);
    }

    EXPECT_EQ(pace.getPaths(), PathPace3D::kFewestPaths);
}

} // namespace haylen::graphics3d
