#include <gtest/gtest.h>

#include <stdexcept>

#include "haylen/3d/particles/Trail3D.hpp"

namespace haylen::particles3d {

// The ribbon that a moving point leaves behind: the points it keeps and how they end.
class Trail3DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 0.125F;
};

TEST_F(Trail3DTest, KeepsAPointForEachDistanceUntilItsLifeEnds) {
    Trail3D trail({.lifetime = 1.0F, .minDistance = 0.5F, .maxPoints = 8});
    trail.setPosition({5.0F, 0.0F, 0.0F});
    trail.update(kStep);
    for (int step = 1; step <= 4; ++step) {
        trail.setPosition({5.0F + static_cast<float>(step) * 0.5F, 0.0F, 0.0F});
        trail.update(kStep);
    }

    // The trail starts where the point first was, and its head stays with the point.
    ASSERT_GE(trail.getCount(), 5U);
    EXPECT_FLOAT_EQ(trail.getPoint(0).x, 7.0F);
    EXPECT_FLOAT_EQ(trail.getPoint(trail.getCount() - 1).x, 5.0F);
    EXPECT_THROW(static_cast<void>(trail.getPoint(trail.getCount())), std::out_of_range);

    trail.emitting = false;
    trail.update(0.75F);
    EXPECT_TRUE(trail.isAlive());
    trail.update(1.0F);
    EXPECT_EQ(trail.getCount(), 0U);
    EXPECT_FALSE(trail.isAlive());
}

TEST_F(Trail3DTest, KeepsItsNewestPointsAndItsOptionsWhenItRefusesOthers) {
    Trail3D trail({.lifetime = 60.0F, .minDistance = 0.5F, .maxPoints = 6});
    for (int step = 0; step < 20; ++step) {
        trail.setPosition({static_cast<float>(step), 0.0F, 0.0F});
        trail.update(kStep);
    }

    EXPECT_EQ(trail.getCount(), 6U);
    EXPECT_THROW(trail.setOptions({.lifetime = 0.0F}), std::invalid_argument);
    EXPECT_FLOAT_EQ(trail.getOptions().lifetime, 60.0F);
    trail.setOptions({.lifetime = 60.0F, .maxPoints = 3});
    EXPECT_EQ(trail.getCount(), 3U);
    EXPECT_FLOAT_EQ(trail.getPoint(0).x, 19.0F);
}

} // namespace haylen::particles3d
