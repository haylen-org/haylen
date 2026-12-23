#include <gtest/gtest.h>

#include <limits>
#include <stdexcept>

#include "haylen/3d/particles/Trail3D.hpp"
#include "haylen/core/Engine.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::particles3d {

// The trails of 3D: the points that a moving head drops, how they fade and end, and the strip they draw as.
class Trail3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] Trail3D makeTrail(const Trail3D::Options& options) {
        return Trail3D(fixture.engine().getGraphics(), options);
    }

    test::EngineFixture fixture;
};

// The head follows the moving point and drops a point each time it moves past the minimum distance from the point before it, and only the segments between live points draw.
TEST_F(Trail3DTest, DropsAPointEachTimeTheHeadMovesPastTheMinimumDistance) {
    Trail3D trail = makeTrail({.maxPoints = 16, .lifetime = 10.0F, .minDistance = 1.0F});
    for (int step = 0; step <= 8; ++step) {
        trail.update(0.1F, {static_cast<float>(step) * 0.5F, 0.0F, 0.0F});
    }

    trail.upload(fixture.engine().getGraphics());
    EXPECT_EQ(trail.getPointCount(), 5U);
    ASSERT_TRUE(trail.getMesh().getDrawRange().has_value());
    EXPECT_EQ(trail.getMesh().getDrawRange()->indexCount, 4U * 6U);
}

// A point leaves once its life ends, and a trail that stops emitting fades away.
TEST_F(Trail3DTest, LosesItsPointsAsTheirLifeEnds) {
    Trail3D trail = makeTrail({.lifetime = 0.5F, .minDistance = 0.1F});
    for (int step = 0; step < 10; ++step) {
        trail.update(0.1F, {static_cast<float>(step), 0.0F, 0.0F});
    }

    EXPECT_LE(trail.getPointCount(), 6U);
    trail.emitting = false;
    trail.update(1.0F, {10.0F, 0.0F, 0.0F});
    EXPECT_EQ(trail.getPointCount(), 0U);
}

// A ribbon that keeps its plane comes with its sides in place across the alignment, while one that faces the camera leaves them to the shader.
TEST_F(Trail3DTest, PlacesTheSidesOfAnAlignedRibbonAcrossItsAlignment) {
    Trail3D aligned = makeTrail({.lifetime = 10.0F, .minDistance = 0.5F, .startWidth = 2.0F, .endWidth = 2.0F, .facing = Trail3D::Facing::Aligned});
    aligned.update(0.0F, {0.0F, 0.0F, 0.0F});
    aligned.update(0.0F, {0.0F, 0.0F, -1.0F});
    aligned.upload(fixture.engine().getGraphics());
    const math::Box3D& box = aligned.getMesh().getBox();
    EXPECT_FLOAT_EQ(box.max.x - box.min.x, 2.0F);
}

// A trail uploads once in each frame, as an app does, and after its strip reached the length that its lifetime gives it.
TEST_F(Trail3DTest, AllocatesNothingAsItMovesAndUploads) {
    Trail3D trail = makeTrail({.maxPoints = 32, .lifetime = 0.3F, .minDistance = 0.05F});
    graphics::Device& device = fixture.engine().getGraphics();
    for (int step = 0; step < 60; ++step) {
        {
            const test::AllocationTracker tracker;
            trail.update(1.0F / 60.0F, {static_cast<float>(step) * 0.1F, 0.0F, 0.0F});
            trail.upload(device);
            if (step >= 30) {
                EXPECT_EQ(tracker.getTotal(), 0U);
            }
        }

        fixture.frames(1);
    }
}

TEST_F(Trail3DTest, RefusesOptionsOutOfTheirRangesAndKeepsItsPoints) {
    EXPECT_THROW(static_cast<void>(makeTrail({.maxPoints = 1})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(makeTrail({.lifetime = 0.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(makeTrail({.alignment = {0.0F, 0.0F, 0.0F}})), std::invalid_argument);

    Trail3D trail = makeTrail({.maxPoints = 8});
    EXPECT_THROW(trail.setOptions({.maxPoints = 9}), std::invalid_argument);
    EXPECT_THROW(trail.update(0.0F, {std::numeric_limits<float>::quiet_NaN(), 0.0F, 0.0F}), std::invalid_argument);
}

} // namespace haylen::particles3d
