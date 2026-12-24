#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <vector>

#include "haylen/math/Math.hpp"
#include "haylen/math/RoundedPolygon2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::math {

// Traces polygons whose corners round into the areas they fill and looks at the curves of their outlines.
class RoundedPolygon2DTest : public ::testing::Test {
  protected:
    using Kind = RoundedPolygon2D::Kind;
    using Outline = RoundedPolygon2D::Outline;

    static constexpr std::size_t kSteps = 32;

    [[nodiscard]] static Outline trace(RoundedPolygon2D::Description description, Vec2 size) {
        Outline outline;
        RoundedPolygon2D(std::move(description)).trace(size, outline);
        return outline;
    }

    // Returns the outline as lines short enough to measure it.
    [[nodiscard]] static std::vector<Vec2> flatten(const Outline& outline) {
        std::vector<Vec2> points;
        for (const RoundedPolygon2D::Curve& curve : outline.curves) {
            for (std::size_t step = 0; step < kSteps; ++step) {
                points.push_back(curve.evaluate(static_cast<float>(step) / static_cast<float>(kSteps)));
            }
        }

        return points;
    }

    [[nodiscard]] static float getArea(const std::vector<Vec2>& points) {
        float area = 0.0F;
        for (std::size_t index = 0; index < points.size(); ++index) {
            area += Vec2::cross(points[index], points[(index + 1) % points.size()]);
        }

        return area * 0.5F;
    }

    // Expects every curve to start where the one before it ends and, where it joins a rounded corner, to leave without a kink.
    static void expectClosed(const Outline& outline, bool smooth) {
        for (std::size_t index = 0; index < outline.curves.size(); ++index) {
            const RoundedPolygon2D::Curve& curve = outline.curves[index];
            const RoundedPolygon2D::Curve& next = outline.curves[(index + 1) % outline.curves.size()];
            EXPECT_EQ(curve.end, next.start) << "Curve " << index;
            if (smooth) {
                const Vec2 arrival = (curve.end - curve.second).getNormalized();
                const Vec2 departure = (next.first - next.start).getNormalized();
                EXPECT_GT(Vec2::dot(arrival, departure), 0.9999F) << "Curve " << index;
            }
        }
    }
};

TEST_F(RoundedPolygon2DTest, ClosesEveryKindWithoutAKinkAtItsRoundedCorners) {
    const std::vector<RoundedPolygon2D::Vertex> arrow{{.position = {0.0F, 0.0F}}, {.position = {1.0F, 0.5F}}, {.position = {0.0F, 1.0F}}, {.position = {0.3F, 0.5F}}};
    for (const Vec2 size : {Vec2{100.0F, 100.0F}, Vec2{160.0F, 60.0F}, Vec2{40.0F, 90.0F}}) {
        for (const float smoothing : {0.0F, 0.6F, 1.0F}) {
            expectClosed(trace({.kind = Kind::Regular, .points = 5, .rounding = 0.2F, .smoothing = smoothing}, size), true);
            expectClosed(trace({.kind = Kind::Star, .points = 8, .innerRadius = 0.7F, .rounding = 0.15F, .innerRounding = 0.3F, .smoothing = smoothing, .rotation = 0.4F}, size), true);
            expectClosed(trace({.kind = Kind::Rectangle, .rounding = 0.5F, .smoothing = smoothing}, size), true);
            expectClosed(trace({.kind = Kind::Custom, .rounding = 0.1F, .smoothing = smoothing, .vertices = arrow}, size), true);
        }

        expectClosed(trace({.kind = Kind::Circle}, size), true);
        expectClosed(trace({.kind = Kind::Pill}, size), true);
        expectClosed(trace({.kind = Kind::Star, .points = 5}, size), false);
    }
}

// A regular polygon and a star have their first corner at the top and lie in the largest square of the area, and a rectangle and a pill fill it.
TEST_F(RoundedPolygon2DTest, PlacesEveryKindInItsArea) {
    const Outline hexagon = trace({.points = 6}, {200.0F, 100.0F});
    ASSERT_EQ(hexagon.corners.size(), 6U);
    EXPECT_NEAR(hexagon.corners[0].vertex.x, 100.0F, 0.001F);
    EXPECT_NEAR(hexagon.corners[0].vertex.y, 0.0F, 0.001F);
    EXPECT_NEAR(getArea(flatten(hexagon)), 1.5F * std::sqrt(3.0F) * 50.0F * 50.0F, 1.0F);

    const Outline star = trace({.kind = Kind::Star, .points = 5, .innerRadius = 0.4F}, {80.0F, 80.0F});
    ASSERT_EQ(star.corners.size(), 10U);
    EXPECT_TRUE(star.corners[0].convex);
    EXPECT_FALSE(star.corners[1].convex);
    EXPECT_NEAR(Vec2::distance(star.corners[1].vertex, {40.0F, 40.0F}), 16.0F, 0.001F);

    const std::vector<Vec2> circle = flatten(trace({.kind = Kind::Circle}, {60.0F, 90.0F}));
    for (const Vec2 point : circle) {
        EXPECT_NEAR(Vec2::distance(point, {30.0F, 45.0F}), 30.0F, 0.02F);
    }

    EXPECT_NEAR(getArea(flatten(trace({.kind = Kind::Pill}, {100.0F, 40.0F}))), 60.0F * 40.0F + Math::kPi * 20.0F * 20.0F, 1.5F);
    EXPECT_NEAR(getArea(flatten(trace({.kind = Kind::Rectangle}, {100.0F, 40.0F}))), 4000.0F, 0.01F);
}

// The arcs of a triangle that is almost a line are smaller than the steps between the numbers around them.
TEST_F(RoundedPolygon2DTest, TracesFiniteCurvesInAnAreaWithoutRoom) {
    for (const float width : {0.0F, 0.0001F, 0.01F, 1.0F}) {
        for (const Kind kind : {Kind::Regular, Kind::Star, Kind::Circle, Kind::Rectangle, Kind::Pill}) {
            for (const float smoothing : {0.0F, 1.0F}) {
                for (const RoundedPolygon2D::Curve& curve : trace({.kind = kind, .points = 3, .rounding = 0.0368345F, .smoothing = smoothing}, {width, 100.0F}).curves) {
                    EXPECT_TRUE(curve.start.isFinite() && curve.first.isFinite() && curve.second.isFinite() && curve.end.isFinite()) << "Width " << width;
                }
            }
        }
    }
}

// Roundings that do not fit a side share it, so two corners of a rectangle never reach past each other.
TEST_F(RoundedPolygon2DTest, FitsTheRoundingToTheSides) {
    const Outline wide = trace({.kind = Kind::Rectangle, .rounding = 5.0F}, {100.0F, 40.0F});
    const std::vector<Vec2> pill = flatten(trace({.kind = Kind::Pill}, {100.0F, 40.0F}));
    EXPECT_NEAR(getArea(flatten(wide)), getArea(pill), 1.0F);

    const Outline smooth = trace({.kind = Kind::Rectangle, .rounding = 0.8F, .smoothing = 1.0F}, {100.0F, 40.0F});
    for (const Vec2 point : flatten(smooth)) {
        EXPECT_GE(point.x, -0.001F);
        EXPECT_GE(point.y, -0.001F);
        EXPECT_LE(point.x, 100.001F);
        EXPECT_LE(point.y, 40.001F);
    }
}

// A vertex close to the line between its neighbors turns by less than the noise of a float once its two sides cancel out.
TEST_F(RoundedPolygon2DTest, KeepsACornerThatBarelyTurnsInItsArea) {
    for (int step = 0; step < 400; ++step) {
        const float middle = 0.2F + static_cast<float>(step) * 0.0015F;
        for (const float offset : {-0.0001F, -0.00003F, 0.00003F, 0.0001F}) {
            const float height = 0.3F + (middle - 0.1F) * 0.125F + offset;
            const std::vector<RoundedPolygon2D::Vertex> vertices{{.position = {0.1F, 0.3F}}, {.position = {middle, height}}, {.position = {0.9F, 0.4F}}, {.position = {0.5F, 0.9F}}};
            for (const RoundedPolygon2D::Curve& curve : trace({.kind = Kind::Custom, .rounding = 0.5F, .smoothing = 0.6F, .vertices = vertices}, {100.0F, 100.0F}).curves) {
                for (const Vec2 point : {curve.start, curve.first, curve.second, curve.end}) {
                    ASSERT_TRUE(point.x > 9.99F && point.x < 90.01F && point.y > 29.99F && point.y < 90.01F) << "Vertex at " << middle << ", " << height;
                }
            }
        }
    }
}

// The vertices of a polygon run either way around it, and the outline always runs clockwise.
TEST_F(RoundedPolygon2DTest, RunsClockwiseWhateverTheOrderOfItsVertices) {
    std::vector<RoundedPolygon2D::Vertex> vertices{{.position = {0.0F, 0.0F}}, {.position = {1.0F, 0.0F}}, {.position = {0.5F, 1.0F}, .rounding = 0.4F}};
    const float forward = getArea(flatten(trace({.kind = Kind::Custom, .vertices = vertices}, {50.0F, 50.0F})));
    std::swap(vertices[0], vertices[2]);
    const float backward = getArea(flatten(trace({.kind = Kind::Custom, .vertices = vertices}, {50.0F, 50.0F})));
    EXPECT_GT(forward, 0.0F);
    EXPECT_NEAR(forward, backward, 0.01F);
}

TEST_F(RoundedPolygon2DTest, RefusesWhatEnclosesNoAreaOfItsOwn) {
    const float nothing = std::numeric_limits<float>::quiet_NaN();
    EXPECT_THROW(RoundedPolygon2D({.points = 2}), std::invalid_argument);
    EXPECT_THROW(RoundedPolygon2D({.points = 129}), std::invalid_argument);
    EXPECT_THROW(RoundedPolygon2D({.rounding = -0.1F}), std::invalid_argument);
    EXPECT_THROW(RoundedPolygon2D({.smoothing = 1.1F}), std::invalid_argument);
    EXPECT_THROW(RoundedPolygon2D({.rotation = nothing}), std::invalid_argument);
    EXPECT_THROW(RoundedPolygon2D({.kind = Kind::Star, .innerRadius = 0.0F}), std::invalid_argument);
    EXPECT_THROW(RoundedPolygon2D({.kind = Kind::Custom}), std::invalid_argument);

    const std::vector<RoundedPolygon2D::Vertex> crossed{{.position = {0.0F, 0.0F}}, {.position = {1.0F, 1.0F}}, {.position = {1.0F, 0.0F}}, {.position = {0.0F, 1.0F}}};
    EXPECT_THROW(RoundedPolygon2D({.kind = Kind::Custom, .vertices = crossed}), std::invalid_argument);
    const std::vector<RoundedPolygon2D::Vertex> repeated{{.position = {0.0F, 0.0F}}, {.position = {1.0F, 1.0F}}, {.position = {1.0F, 1.0F}}, {.position = {0.0F, 1.0F}}};
    EXPECT_THROW(RoundedPolygon2D({.kind = Kind::Custom, .vertices = repeated}), std::invalid_argument);
}

TEST_F(RoundedPolygon2DTest, TracesAgainInTheSameStorage) {
    const RoundedPolygon2D star({.kind = Kind::Star, .points = 12, .rounding = 0.1F, .smoothing = 0.5F});
    Outline outline;
    star.trace({100.0F, 100.0F}, outline);
    const test::AllocationTracker tracker;
    star.trace({140.0F, 90.0F}, outline);
    EXPECT_EQ(tracker.getAllocations(), 0U);
}

} // namespace haylen::math
