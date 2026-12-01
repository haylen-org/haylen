#include <gtest/gtest.h>

#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/math/GerstnerWaves3D.hpp"
#include "haylen/math/Math.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::math {

class GerstnerWaves3DTest : public ::testing::Test {
  protected:
    // Returns the message of the `std::invalid_argument` that making the waves throws, or an empty text when it throws none.
    [[nodiscard]] static std::string refusal(std::vector<GerstnerWaves3D::Wave> waves) {
        try {
            static_cast<void>(GerstnerWaves3D(std::move(waves)));
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }
};

TEST_F(GerstnerWaves3DTest, LeavesStillWaterFlatWithoutWaves) {
    const GerstnerWaves3D still;
    const GerstnerWaves3D::Sample sample = still.sample({3.0F, -2.0F}, 7.0F);
    EXPECT_FLOAT_EQ(sample.height, 0.0F);
    EXPECT_FLOAT_EQ(sample.normal.y, 1.0F);
    EXPECT_TRUE(sample.velocity.isZero());
    EXPECT_FLOAT_EQ(still.getMaxHeight(), 0.0F);
}

// A wave without steepness is a sine that travels at the speed that deep water gives its length, the square root of gravity times the length over a turn.
TEST_F(GerstnerWaves3DTest, MovesASmoothWaveAtTheSpeedOfDeepWater) {
    const GerstnerWaves3D waves({{.direction = {1.0F, 0.0F}, .wavelength = 10.0F, .amplitude = 0.5F, .steepness = 0.0F}});
    EXPECT_NEAR(waves.sample({2.5F, 0.0F}, 0.0F).height, 0.5F, 1.0e-5F);
    EXPECT_FLOAT_EQ(waves.getMaxHeight(), 0.5F);

    const float speed = std::sqrt(Math::kStandardGravity * 10.0F / Math::kTau);
    EXPECT_NEAR(waves.sample({2.5F + speed * 1.3F, 0.0F}, 1.3F).height, 0.5F, 1.0e-4F);

    const GerstnerWaves3D::Sample crossing = waves.sample({0.0F, 0.0F}, 0.0F);
    const float frequency = std::sqrt(Math::kStandardGravity * Math::kTau / 10.0F);
    EXPECT_NEAR(crossing.velocity.y, -0.5F * frequency, 1.0e-4F);
    EXPECT_LT(crossing.normal.x, 0.0F);
    EXPECT_NEAR(waves.sample({2.5F, 0.0F}, 0.0F).velocity.y, 0.0F, 1.0e-4F);
}

// The surface over a point is the water that moved there from where it rests, so the height of a sample matches the displacement of the water under it.
TEST_F(GerstnerWaves3DTest, FindsTheSurfaceOverAPointOfSharpWaves) {
    const GerstnerWaves3D waves({{.direction = {1.0F, 0.5F}, .wavelength = 12.0F, .amplitude = 0.6F, .steepness = 0.8F}, {.direction = {-0.3F, 1.0F}, .wavelength = 5.0F, .amplitude = 0.2F, .steepness = 0.7F, .phase = 1.0F}});
    const test::AllocationTracker tracker;
    for (float x = -6.0F; x < 6.0F; x += 0.7F) {
        const Vec3 moved = waves.getDisplacement({x, 1.5F}, 2.0F);
        const GerstnerWaves3D::Sample sample = waves.sample({x + moved.x, 1.5F + moved.z}, 2.0F);
        EXPECT_NEAR(sample.height, moved.y, 1.0e-3F);
        EXPECT_GT(sample.normal.y, 0.0F);
        EXPECT_NEAR(sample.normal.getLength(), 1.0F, 1.0e-5F);
    }

    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_FLOAT_EQ(waves.getMaxHeight(), 0.8F);
}

TEST_F(GerstnerWaves3DTest, RefusesWavesItCannotMove) {
    const std::string sentence = "A Gerstner wave needs a direction that is not zero, a wavelength above zero, an amplitude of zero or more, a steepness from 0 to 1 and a finite phase.";
    EXPECT_EQ(refusal({{.wavelength = 0.0F}}), sentence);
    EXPECT_EQ(refusal({{.direction = {0.0F, 0.0F}}}), sentence);
    EXPECT_EQ(refusal({{.steepness = 1.5F}}), sentence);
    EXPECT_EQ(refusal(std::vector<GerstnerWaves3D::Wave>(GerstnerWaves3D::kMaxWaves + 1)), "Gerstner waves take at most 64 waves.");
    EXPECT_TRUE(refusal({{}}).empty());
}

} // namespace haylen::math
