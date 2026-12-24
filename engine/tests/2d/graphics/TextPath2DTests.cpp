#include <gtest/gtest.h>

#include <array>
#include <limits>
#include <numbers>
#include <stdexcept>

#include "haylen/2d/graphics/Path2D.hpp"
#include "haylen/2d/graphics/TextPath2D.hpp"
#include "haylen/math/Spline2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// An open path measures its lines and goes on straight past its ends along its first and last line.
TEST(TextPath2DTest, FollowsTheLinesOfAnOpenPath) {
    const std::array<math::Vec2, 4> points{math::Vec2{0.0F, 0.0F}, math::Vec2{10.0F, 0.0F}, math::Vec2{10.0F, 0.0F}, math::Vec2{10.0F, 10.0F}};
    const TextPath2D path(points);
    EXPECT_FALSE(path.isClosed());
    EXPECT_EQ(path.getPoints().size(), 3U);
    EXPECT_FLOAT_EQ(path.getLength(), 20.0F);

    const TextPath2D::Frame along = path.getFrame(15.0F);
    EXPECT_EQ(along.point, (math::Vec2{10.0F, 5.0F}));
    EXPECT_EQ(along.tangent, (math::Vec2{0.0F, 1.0F}));
    EXPECT_EQ(path.getFrame(-2.0F).point, (math::Vec2{-2.0F, 0.0F}));
    EXPECT_EQ(path.getFrame(25.0F).point, (math::Vec2{10.0F, 15.0F}));
    EXPECT_FLOAT_EQ(path.getLineEnd(4.0F), 10.0F);
    EXPECT_FLOAT_EQ(path.wrap(-3.0F), -3.0F);
}

// A closed path goes around as often as the distance does, in both directions, and its lines end past the distance.
TEST(TextPath2DTest, GoesAroundAClosedPath) {
    const std::array<math::Vec2, 4> square{math::Vec2{0.0F, 0.0F}, math::Vec2{10.0F, 0.0F}, math::Vec2{10.0F, 10.0F}, math::Vec2{0.0F, 10.0F}};
    const TextPath2D path(square, true);
    EXPECT_FLOAT_EQ(path.getLength(), 40.0F);
    EXPECT_EQ(path.getFrame(45.0F).point, path.getFrame(5.0F).point);

    const TextPath2D::Frame before = path.getFrame(-5.0F);
    EXPECT_EQ(before.point, (math::Vec2{0.0F, 5.0F}));
    EXPECT_EQ(before.tangent, (math::Vec2{0.0F, -1.0F}));
    EXPECT_FLOAT_EQ(path.getLineEnd(45.0F), 50.0F);
    EXPECT_FLOAT_EQ(path.wrap(-5.0F), 35.0F);
    EXPECT_FLOAT_EQ(path.wrap(85.0F), 5.0F);
}

// The alignment puts the start of the text at the start of the path, around its middle or before its end, and the offset moves it along.
TEST(TextPath2DTest, PlacesTextByItsAlignmentAndOffset) {
    const std::array<math::Vec2, 2> line{math::Vec2{0.0F, 0.0F}, math::Vec2{20.0F, 0.0F}};
    TextPath2D path(line);
    path.setOffset(1.0F);
    EXPECT_FLOAT_EQ(path.getTextStart(6.0F), 1.0F);

    path.setAlignment(TextPath2D::Alignment::Center);
    EXPECT_FLOAT_EQ(path.getTextStart(6.0F), 8.0F);

    path.setAlignment(TextPath2D::Alignment::End);
    EXPECT_FLOAT_EQ(path.getTextStart(6.0F), 15.0F);
}

// A closed circle of a path and a closed spline keep their closing, and lines within a fine tolerance of the curve have nearly its length.
TEST(TextPath2DTest, FollowsTheCurvesOfPathsAndSplines) {
    Path2D circle;
    circle.arc({}, 10.0F, 0.0F, 2.0F * std::numbers::pi_v<float>);
    circle.close();
    const TextPath2D around = TextPath2D::fromPath(circle, 0.01F);
    EXPECT_TRUE(around.isClosed());
    EXPECT_NEAR(around.getLength(), 20.0F * std::numbers::pi_v<float>, 0.05F);

    const math::Spline2D loop({{0.0F, 0.0F}, {10.0F, 0.0F}, {10.0F, 10.0F}, {0.0F, 10.0F}}, math::Spline2D::Kind::CatmullRom, true);
    const TextPath2D spline = TextPath2D::fromSpline(loop, 0.01F);
    EXPECT_TRUE(spline.isClosed());
    EXPECT_NEAR(spline.getLength(), loop.getLength(), 0.05F);
}

// A line too short to change the length of a long path, such as the last step of a curve, has no direction and leaves the path.
TEST(TextPath2DTest, DropsALineTooShortForItsLength) {
    const std::array<math::Vec2, 4> points{math::Vec2{0.0F, 0.0F}, math::Vec2{1e6F, 0.0F}, math::Vec2{1e6F, 1e-3F}, math::Vec2{1e6F, 1e6F}};
    const TextPath2D path(points);
    EXPECT_EQ(path.getPoints().size(), 3U);
    EXPECT_EQ(path.getFrame(1e6F).tangent, math::Vec2(0.0F, 1.0F));

    const std::array<math::Vec2, 4> loop{math::Vec2{0.0F, 0.0F}, math::Vec2{1e6F, 0.0F}, math::Vec2{1e6F, 1e6F}, math::Vec2{0.0F, 1e-3F}};
    const TextPath2D closed(loop, true);
    EXPECT_EQ(closed.getPoints().size(), 4U);
    EXPECT_EQ(closed.getPoints().back(), closed.getPoints().front());
}

// Points without length, a value that is not finite and a path of several outlines give text no line to follow.
TEST(TextPath2DTest, RefusesWhatHasNoLineToFollow) {
    const std::array<math::Vec2, 2> same{math::Vec2{3.0F, 4.0F}, math::Vec2{3.0F, 4.0F}};
    EXPECT_THROW(TextPath2D{same}, std::invalid_argument);

    // Points so near that their distance is zero, and so far apart that it has no number.
    const std::array<math::Vec2, 2> near{math::Vec2{0.0F, 0.0F}, math::Vec2{1e-30F, 0.0F}};
    EXPECT_THROW(TextPath2D{near}, std::invalid_argument);
    const std::array<math::Vec2, 2> far{math::Vec2{-3e38F, 0.0F}, math::Vec2{3e38F, 0.0F}};
    EXPECT_THROW(TextPath2D{far}, std::invalid_argument);

    const std::array<math::Vec2, 2> line{math::Vec2{0.0F, 0.0F}, math::Vec2{1.0F, 0.0F}};
    TextPath2D path(line);
    EXPECT_THROW(path.setOffset(std::numeric_limits<float>::infinity()), std::invalid_argument);

    Path2D two;
    two.moveTo({0.0F, 0.0F});
    two.lineTo({1.0F, 0.0F});
    two.moveTo({0.0F, 1.0F});
    two.lineTo({1.0F, 1.0F});
    try {
        static_cast<void>(TextPath2D::fromPath(two));
        FAIL() << "A path of two outlines makes a text path.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "A text path follows one outline of a path, and this path has 2.");
    }
}

} // namespace haylen::graphics2d
