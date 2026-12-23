#include <gtest/gtest.h>

#include <limits>
#include <stdexcept>
#include <vector>

#include "haylen/3d/graphics/TextPath3D.hpp"
#include "haylen/math/CurveFrame3D.hpp"
#include "haylen/math/Spline3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Measures the curve that a text of the world follows: the frame at a distance, where the text starts and what a path refuses.
class TextPath3DTest : public ::testing::Test {
  protected:
    // A frame at the point whose text runs along the tangent with its glyphs up along the normal.
    [[nodiscard]] static math::CurveFrame3D at(math::Vec3 position, math::Vec3 tangent, math::Vec3 normal) {
        return {.position = position, .tangent = tangent, .normal = normal, .binormal = math::Vec3::cross(tangent, normal)};
    }

    // A straight line of four meters along the x axis.
    [[nodiscard]] static TextPath3D makeLine() {
        return {{at({}, math::Vec3::right(), math::Vec3::up()), at({4.0F, 0.0F, 0.0F}, math::Vec3::right(), math::Vec3::up())}, 4.0F, false};
    }
};

// The place along an open path stays between its ends, and the frame between two frames turns with them and keeps directions of the length of 1 that stand square on each other.
TEST_F(TextPath3DTest, GivesTheFrameAtADistance) {
    const TextPath3D line = makeLine();
    EXPECT_TRUE(math::Vec3::approximately(line.getFrame(1.0F).position, {1.0F, 0.0F, 0.0F}));
    EXPECT_TRUE(math::Vec3::approximately(line.getFrame(-2.0F).position, {}));
    EXPECT_TRUE(math::Vec3::approximately(line.getFrame(9.0F).position, {4.0F, 0.0F, 0.0F}));

    const TextPath3D bend({at({}, math::Vec3::right(), math::Vec3::up()), at({1.0F, 1.0F, 0.0F}, math::Vec3::up(), {-1.0F, 0.0F, 0.0F})}, 1.5F, false);
    const math::CurveFrame3D middle = bend.getFrame(0.75F);
    const float diagonal = 0.70710678F;
    EXPECT_TRUE(math::Vec3::approximately(middle.tangent, {diagonal, diagonal, 0.0F}));
    EXPECT_TRUE(math::Vec3::approximately(middle.normal, {-diagonal, diagonal, 0.0F}));
    EXPECT_TRUE(math::Vec3::approximately(middle.binormal, {0.0F, 0.0F, 1.0F}));
}

// A closed path goes around in both directions, and two frames that turn right around leave the frame between them to the nearer one.
TEST_F(TextPath3DTest, GoesAroundAClosedCurve) {
    const math::CurveFrame3D there = at({}, math::Vec3::right(), math::Vec3::up());
    const math::CurveFrame3D back = at({2.0F, 0.0F, 0.0F}, {-1.0F, 0.0F, 0.0F}, math::Vec3::up());
    const TextPath3D loop({there, back, there}, 4.0F, true);
    EXPECT_TRUE(math::Vec3::approximately(loop.getFrame(5.0F).position, loop.getFrame(1.0F).position));
    EXPECT_TRUE(math::Vec3::approximately(loop.getFrame(-1.0F).position, loop.getFrame(3.0F).position));
    EXPECT_TRUE(math::Vec3::approximately(loop.getFrame(0.9F).tangent, math::Vec3::right()));
    EXPECT_TRUE(math::Vec3::approximately(loop.getFrame(1.0F).tangent, {-1.0F, 0.0F, 0.0F}));
}

// The alignment picks which ends of the text and the path meet, and the offset moves the text from there.
TEST_F(TextPath3DTest, StartsTheTextByItsAlignment) {
    TextPath3D line = makeLine();
    EXPECT_FLOAT_EQ(line.getTextStart(1.0F), 0.0F);
    line.setAlignment(TextPath3D::Alignment::Center);
    EXPECT_FLOAT_EQ(line.getTextStart(1.0F), 1.5F);
    line.setAlignment(TextPath3D::Alignment::End);
    line.setOffset(-0.5F);
    EXPECT_FLOAT_EQ(line.getTextStart(1.0F), 2.5F);
}

TEST_F(TextPath3DTest, FollowsASpline) {
    const math::Spline3D spline(std::vector<math::Vec3>{{0.0F, 0.0F, 0.0F}, {2.0F, 0.0F, 0.0F}, {4.0F, 0.0F, 0.0F}});
    const TextPath3D path = TextPath3D::fromSpline(spline);
    EXPECT_NEAR(path.getLength(), 4.0F, 1e-3F);
    EXPECT_FALSE(path.isClosed());
    EXPECT_TRUE(math::Vec3::approximately(path.getFrame(2.0F).position, {2.0F, 0.0F, 0.0F}, 1e-2F));
    EXPECT_TRUE(math::Vec3::approximately(path.getFrame(2.0F).normal, math::Vec3::up(), 1e-3F));
}

TEST_F(TextPath3DTest, RefusesFramesAndNumbersThatMeasureNoCurve) {
    const math::CurveFrame3D frame = at({}, math::Vec3::right(), math::Vec3::up());
    EXPECT_THROW(TextPath3D({frame}, 1.0F, false), std::invalid_argument);
    EXPECT_THROW(TextPath3D({frame, frame}, 0.0F, false), std::invalid_argument);
    EXPECT_THROW(TextPath3D({frame, at({}, math::Vec3::up(), math::Vec3::up())}, 1.0F, false), std::invalid_argument);

    TextPath3D line = makeLine();
    EXPECT_THROW(line.setOffset(std::numeric_limits<float>::infinity()), std::invalid_argument);
    EXPECT_THROW(line.setDistance(std::numeric_limits<float>::quiet_NaN()), std::invalid_argument);
    EXPECT_EQ(line.getOffset(), 0.0F);
}

} // namespace haylen::graphics3d
