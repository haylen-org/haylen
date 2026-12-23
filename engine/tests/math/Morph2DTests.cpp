#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <random>
#include <utility>
#include <vector>

#include "haylen/math/Math.hpp"
#include "haylen/math/Morph2D.hpp"
#include "haylen/math/RoundedPolygon2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::math {

// Morphs outlines into each other and looks at the curves between them.
class Morph2DTest : public ::testing::Test {
  protected:
    using Kind = RoundedPolygon2D::Kind;
    using Outline = RoundedPolygon2D::Outline;

    static constexpr Vec2 kSize{100.0F, 100.0F};
    static constexpr std::size_t kSteps = 64;

    [[nodiscard]] static Outline trace(RoundedPolygon2D::Description description) {
        Outline outline;
        RoundedPolygon2D(std::move(description)).trace(kSize, outline);
        return outline;
    }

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

    // Returns how far the point lies from the nearest of the points of an outline.
    [[nodiscard]] static float getDistance(Vec2 point, const std::vector<Vec2>& outline) {
        float nearest = Vec2::distance(point, outline.front());
        for (std::size_t index = 0; index < outline.size(); ++index) {
            const Vec2 from = outline[index];
            const Vec2 along = outline[(index + 1) % outline.size()] - from;
            const float length = along.getLengthSquared();
            const float share = length > 0.0F ? std::clamp(Vec2::dot(point - from, along) / length, 0.0F, 1.0F) : 0.0F;
            nearest = std::min(nearest, Vec2::distance(point, from + along * share));
        }

        return nearest;
    }

    static void expectSame(const Outline& found, const Outline& expected) {
        const std::vector<Vec2> outline = flatten(expected);
        const std::vector<Vec2> points = flatten(found);
        for (std::size_t index = 0; index < points.size(); index += kSteps / 4) {
            EXPECT_LT(getDistance(points[index], outline), 0.1F);
        }

        EXPECT_NEAR(getArea(points), getArea(outline), 5.0F);
    }

    // Returns a polygon of its own vertices around a middle, whose corners follow each other by their angles, so its sides never cross. The first two lie close to the middle, where they make a flat notch.
    [[nodiscard]] static std::vector<RoundedPolygon2D::Vertex> makeVertices(std::mt19937& random) {
        const auto next = [&random] { return static_cast<float>(random() % 1024) / 1024.0F; };
        const std::size_t count = 5 + random() % 4;
        std::vector<RoundedPolygon2D::Vertex> vertices;
        for (std::size_t index = 0; index < count; ++index) {
            const float angle = (static_cast<float>(index) + next() * 0.8F) * Math::kTau / static_cast<float>(count);
            const float radius = index < 2 ? 0.05F + next() * 0.05F : 0.3F + next() * 0.15F;
            vertices.push_back({.position = Vec2{0.5F, 0.5F} + Vec2::fromAngle(angle, radius)});
        }

        return vertices;
    }

    // Turns the vertices half a turn around the middle of the area.
    [[nodiscard]] static std::vector<RoundedPolygon2D::Vertex> turn(std::vector<RoundedPolygon2D::Vertex> vertices) {
        for (RoundedPolygon2D::Vertex& vertex : vertices) {
            vertex.position = Vec2{1.0F, 1.0F} - vertex.position;
        }

        return vertices;
    }

    static void expectClosed(const Outline& outline) {
        for (std::size_t index = 0; index < outline.curves.size(); ++index) {
            EXPECT_EQ(outline.curves[index].end, outline.curves[(index + 1) % outline.curves.size()].start) << "Curve " << index;
        }
    }
};

TEST_F(Morph2DTest, ShowsBothPolygonsAtItsEnds) {
    const std::vector<RoundedPolygon2D::Description> polygons{{.kind = Kind::Circle}, {.points = 3, .rounding = 0.3F}, {.kind = Kind::Star, .points = 9, .innerRadius = 0.75F, .rounding = 0.2F, .smoothing = 0.4F}, {.kind = Kind::Rectangle}, {.kind = Kind::Star, .points = 4, .innerRadius = 0.2F}};
    for (const RoundedPolygon2D::Description& from : polygons) {
        for (const RoundedPolygon2D::Description& to : polygons) {
            const Outline start = trace(from);
            const Outline finish = trace(to);
            Morph2D morph;
            morph.match(start, finish);
            Outline shown;
            morph.trace(0.0F, shown);
            expectSame(shown, start);
            expectClosed(shown);
            morph.trace(1.0F, shown);
            expectSame(shown, finish);
            morph.trace(0.5F, shown);
            expectClosed(shown);
        }
    }
}

// The corners of two rectangles of the same kind turn into each other, so a point in the middle of the way lies halfway between them and nothing turns around the outline.
TEST_F(Morph2DTest, TurnsEachCornerIntoTheClosestOne) {
    const Outline sharp = trace({.kind = Kind::Rectangle});
    const Outline round = trace({.kind = Kind::Rectangle, .rounding = 1.0F});
    Morph2D morph;
    morph.match(sharp, round);
    Outline shown;
    morph.trace(0.5F, shown);
    ASSERT_EQ(shown.corners.size(), 4U);
    for (const RoundedPolygon2D::Corner& corner : shown.corners) {
        const bool found = std::ranges::any_of(sharp.corners, [&corner](const RoundedPolygon2D::Corner& other) { return Vec2::distance(corner.vertex, other.vertex) < 0.001F; });
        EXPECT_TRUE(found);
    }

    const float area = getArea(flatten(shown));
    EXPECT_LT(area, getArea(flatten(sharp)));
    EXPECT_GT(area, getArea(flatten(round)));
}

// The outline of a progress is an outline like any other, so a morph that starts from it goes on without a jump.
TEST_F(Morph2DTest, StartsFromTheOutlineOfAnotherMorph) {
    Morph2D first;
    first.match(trace({.kind = Kind::Star, .points = 6, .rounding = 0.1F}), trace({.kind = Kind::Circle}));
    Outline middle;
    first.trace(0.4F, middle);
    EXPECT_GE(middle.corners.size(), 6U);

    const Outline goal = trace({.kind = Kind::Pill});
    Morph2D second;
    second.match(middle, goal);
    Outline shown;
    second.trace(0.0F, shown);
    expectSame(shown, middle);
    second.trace(1.0F, shown);
    expectSame(shown, goal);
}

// The notch of a chevron lies closest to the one of the same chevron upside down, and the tips still turn into each other, so the outline between them keeps corners that a circle matches.
TEST_F(Morph2DTest, KeepsCornersThatPointOutWhenAFlipIsInterrupted) {
    const std::vector<RoundedPolygon2D::Vertex> chevron{{.position = {0.5F, 0.0F}}, {.position = {1.0F, 1.0F}}, {.position = {0.6F, 0.6F}}, {.position = {0.4F, 0.6F}}, {.position = {0.0F, 1.0F}}};
    Morph2D flip;
    flip.match(trace({.kind = Kind::Custom, .vertices = chevron}), trace({.kind = Kind::Custom, .vertices = turn(chevron)}));
    Outline middle;
    flip.trace(0.5F, middle);
    EXPECT_TRUE(std::ranges::any_of(middle.corners, &RoundedPolygon2D::Corner::convex));

    const Outline circle = trace({.kind = Kind::Circle});
    Morph2D onward;
    onward.match(middle, circle);
    ASSERT_FALSE(onward.getPairs().empty());
    Outline shown;
    onward.trace(0.0F, shown);
    expectSame(shown, middle);
    onward.trace(1.0F, shown);
    expectSame(shown, circle);
}

// Each polygon turns half a turn on its way and then goes on into a shape without a notch and into another polygon, and every morph stops halfway.
TEST_F(Morph2DTest, GoesOnThroughAChainOfInterruptedMorphs) {
    std::mt19937 random(20);
    for (int chain = 0; chain < 100; ++chain) {
        std::vector<RoundedPolygon2D::Vertex> vertices = makeVertices(random);
        Outline shown = trace({.kind = Kind::Custom, .vertices = vertices});
        for (int step = 0; step < 6; ++step) {
            const bool smooth = step % 3 == 1;
            if (!smooth) {
                vertices = step % 3 == 0 ? turn(vertices) : makeVertices(random);
            }

            const Outline goal = smooth ? trace({.points = 3 + step}) : trace({.kind = Kind::Custom, .rounding = static_cast<float>(step) * 0.1F, .vertices = vertices});
            Morph2D morph;
            morph.match(shown, goal);
            ASSERT_FALSE(morph.getPairs().empty()) << "Chain " << chain << ", step " << step;
            Outline finished;
            morph.trace(1.0F, finished);
            expectSame(finished, goal);
            morph.trace(0.5F, shown);
            ASSERT_FALSE(shown.corners.empty());
            expectClosed(shown);
        }
    }
}

// A polygon squeezed into a line has no corner that turns, so none of its corners turns like one of the other outline.
TEST_F(Morph2DTest, OpensAPolygonThatHasNoWidth) {
    Outline line;
    RoundedPolygon2D({.kind = Kind::Custom, .vertices = {{.position = {0.5F, 0.0F}}, {.position = {1.0F, 1.0F}}, {.position = {0.0F, 0.8F}}}}).trace({0.0F, 100.0F}, line);
    ASSERT_FALSE(line.curves.empty());
    const Outline goal = trace({.kind = Kind::Pill});
    Morph2D morph;
    morph.match(line, goal);
    ASSERT_FALSE(morph.getPairs().empty());
    Outline shown;
    morph.trace(1.0F, shown);
    expectSame(shown, goal);
}

TEST_F(Morph2DTest, HoldsOneOutlineAtEveryProgress) {
    const Outline outline = trace({.points = 7, .rounding = 0.2F});
    Morph2D morph;
    morph.hold(outline);
    ASSERT_EQ(morph.getPairs().size(), outline.curves.size());
    Outline shown;
    morph.trace(0.7F, shown);
    expectSame(shown, outline);
}

TEST_F(Morph2DTest, MatchesAgainInTheSameStorage) {
    const Outline star = trace({.kind = Kind::Star, .points = 10, .rounding = 0.1F});
    const Outline circle = trace({.kind = Kind::Circle});
    Morph2D morph;
    Outline shown;
    morph.match(star, circle);
    morph.trace(0.5F, shown);
    const test::AllocationTracker tracker;
    morph.match(star, circle);
    morph.trace(0.6F, shown);
    EXPECT_EQ(tracker.getAllocations(), 0U);
}

} // namespace haylen::math
