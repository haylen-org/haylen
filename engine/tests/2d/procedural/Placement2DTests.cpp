#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include "haylen/2d/procedural/Placement2D.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Segment2D.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::procedural2d {

// Places entities and checks them against the shapes they occupy, in map coordinates.
class Placement2DTest : public ::testing::Test {
  protected:
    [[nodiscard]] static haylen::math::Vec2 turn(haylen::math::Vec2 point, float angle) {
        return {point.x * std::cos(angle) - point.y * std::sin(angle), point.x * std::sin(angle) + point.y * std::cos(angle)};
    }

    // Returns the corners of the footprint of a rectangle or a polygon placed at the entity.
    [[nodiscard]] static std::vector<haylen::math::Vec2> corners(const Placement2D::Shape& shape, const Placement2D::Entity& entity) {
        std::vector<haylen::math::Vec2> local = shape.points;
        if (shape.kind == Placement2D::Shape::Kind::Rectangle) {
            const haylen::math::Vec2 half = shape.size * 0.5F;
            local = {{-half.x, -half.y}, {half.x, -half.y}, {half.x, half.y}, {-half.x, half.y}};
        }

        std::vector<haylen::math::Vec2> placed;
        for (const haylen::math::Vec2 point : local) {
            placed.push_back(entity.position + turn(shape.center, entity.rotation) + turn(point, shape.rotation + entity.rotation));
        }

        return placed;
    }

    // Tells whether two outlines overlap: an edge of one crosses an edge of the other, or one holds a corner of the other.
    [[nodiscard]] static bool overlaps(const std::vector<haylen::math::Vec2>& lhs, const std::vector<haylen::math::Vec2>& rhs) {
        for (std::size_t first = 0; first < lhs.size(); ++first) {
            for (std::size_t second = 0; second < rhs.size(); ++second) {
                if (haylen::math::Geometry2D::intersection(haylen::math::Segment2D{lhs[first], lhs[(first + 1) % lhs.size()]}, haylen::math::Segment2D{rhs[second], rhs[(second + 1) % rhs.size()]})) {
                    return true;
                }
            }
        }

        return haylen::math::Geometry2D::contains(lhs, rhs.front()) || haylen::math::Geometry2D::contains(rhs, lhs.front());
    }
};

// Every circle lies inside the area, keeps the larger gap of the two kinds from every other circle and the margin of its kind from the forbidden lake.
TEST_F(Placement2DTest, KeepsEveryFootprintApartAndInsideTheArea) {
    Placement2D::Options options{.area = {0.0F, 0.0F, 800.0F, 600.0F}};
    options.kinds.push_back({.count = 40, .footprint = {.center = {0.0F, 6.0F}, .radius = 12.0F}, .spacing = 10.0F, .margin = 30.0F});
    options.kinds.push_back({.count = 60, .footprint = {.radius = 6.0F}, .spacing = 2.0F, .margin = 4.0F});
    options.forbidden.push_back({.center = {400.0F, 300.0F}, .radius = 120.0F});
    haylen::math::Random random(7);
    const Placement2D::Result result = Placement2D::place(options, random);
    ASSERT_EQ(result.entities.size(), 100U);
    EXPECT_EQ(result.missing, (std::vector<std::size_t>{0, 0}));

    for (std::size_t index = 0; index < result.entities.size(); ++index) {
        const Placement2D::Entity& entity = result.entities[index];
        const Placement2D::Kind& kind = options.kinds[entity.kind];
        const haylen::math::Vec2 center = entity.position + kind.footprint.center;
        EXPECT_GE(center.x - kind.footprint.radius, 0.0F);
        EXPECT_LE(center.y + kind.footprint.radius, 600.0F);
        EXPECT_GE(haylen::math::Vec2::distance(center, {400.0F, 300.0F}), 120.0F + kind.footprint.radius + kind.margin);

        for (std::size_t other = index + 1; other < result.entities.size(); ++other) {
            const Placement2D::Kind& otherKind = options.kinds[result.entities[other].kind];
            const haylen::math::Vec2 otherCenter = result.entities[other].position + otherKind.footprint.center;
            EXPECT_GE(haylen::math::Vec2::distance(center, otherCenter), kind.footprint.radius + otherKind.footprint.radius + std::max(kind.spacing, otherKind.spacing));
        }
    }

    haylen::math::Random again(7);
    const Placement2D::Result repeated = Placement2D::place(options, again);
    ASSERT_EQ(repeated.entities.size(), result.entities.size());
    EXPECT_EQ(repeated.entities.back().position, result.entities.back().position);
}

// A large kind without a gap and a small kind with a wide one keep the wider gap from each other, which reaches farther than either kind reaches from its own kind.
TEST_F(Placement2DTest, KeepsTheWiderGapBetweenKindsOfDifferentSizes) {
    Placement2D::Options options{.area = {0.0F, 0.0F, 1000.0F, 21.0F}, .order = Placement2D::Order::Listed};
    options.kinds.push_back({.count = 30, .footprint = {.radius = 10.0F}});
    options.kinds.push_back({.count = 200, .footprint = {.radius = 0.1F}, .spacing = 15.0F});
    haylen::math::Random random(5);
    const Placement2D::Result result = Placement2D::place(options, random);
    ASSERT_GT(result.entities.size(), 40U);

    std::size_t tooClose = 0;
    for (std::size_t first = 0; first < result.entities.size(); ++first) {
        const Placement2D::Kind& kind = options.kinds[result.entities[first].kind];
        for (std::size_t second = first + 1; second < result.entities.size(); ++second) {
            const Placement2D::Kind& otherKind = options.kinds[result.entities[second].kind];
            const float distance = haylen::math::Vec2::distance(result.entities[first].position, result.entities[second].position);
            if (distance < kind.footprint.radius + otherKind.footprint.radius + std::max(kind.spacing, otherKind.spacing)) {
                ++tooClose;
            }
        }
    }

    EXPECT_EQ(tooClose, 0U);
}

// A long thin map holds its entities in a grid of a bounded count of cells, not in one cell per stretch of the size of an entity along its length.
TEST_F(Placement2DTest, BoundsTheGridOfALongThinMap) {
    Placement2D::Options options{.area = {0.0F, 0.0F, 1.0e8F, 4.0F}};
    options.kinds.push_back({.count = 1, .footprint = {.radius = 1.0F}});
    haylen::math::Random random(1);
    const test::AllocationTracker tracker;
    const Placement2D::Result result = Placement2D::place(options, random);
    EXPECT_EQ(result.entities.size(), 1U);

    // The grid holds at most 2048 by 2048 cells of one entity index each.
    EXPECT_LE(tracker.getLargest(), std::size_t{2048} * 2048 * sizeof(std::uint32_t));
}

// Long thin planks stack row over row, which only their real rectangles allow, and turned rectangles and triangles never overlap one another or the forbidden polygon.
TEST_F(Placement2DTest, MeasuresTheRealShapesOfRectanglesAndPolygons) {
    Placement2D::Options planks{.area = {0.0F, 0.0F, 100.0F, 60.0F}, .attempts = 400};
    planks.kinds.push_back({.count = 8, .footprint = {.kind = Placement2D::Shape::Kind::Rectangle, .size = {80.0F, 4.0F}}, .spacing = 1.0F});
    haylen::math::Random random(3);
    const Placement2D::Result stacked = Placement2D::place(planks, random);
    EXPECT_GE(stacked.entities.size(), 6U) << "A circle around each plank would hold only one of them.";

    Placement2D::Options options{.area = {0.0F, 0.0F, 600.0F, 400.0F}, .attempts = 60};
    const Placement2D::Shape triangle{.kind = Placement2D::Shape::Kind::Polygon, .points = {{0.0F, -20.0F}, {18.0F, 14.0F}, {-18.0F, 14.0F}}};
    options.kinds.push_back({.count = 30, .footprint = {.kind = Placement2D::Shape::Kind::Rectangle, .size = {50.0F, 10.0F}, .rotation = 0.3F}, .rotate = true});
    options.kinds.push_back({.count = 30, .footprint = triangle, .spacing = 3.0F, .rotate = true});
    const Placement2D::Shape wall{.kind = Placement2D::Shape::Kind::Polygon, .center = {300.0F, 200.0F}, .points = {{-200.0F, -10.0F}, {200.0F, -10.0F}, {200.0F, 10.0F}, {-200.0F, 10.0F}}};
    options.forbidden.push_back(wall);
    const Placement2D::Result result = Placement2D::place(options, random);
    ASSERT_GT(result.entities.size(), 40U);

    const std::vector<haylen::math::Vec2> blocked = corners(wall, {});
    std::vector<std::vector<haylen::math::Vec2>> placed;
    for (const Placement2D::Entity& entity : result.entities) {
        placed.push_back(corners(options.kinds[entity.kind].footprint, entity));
        EXPECT_FALSE(overlaps(placed.back(), blocked));

        for (const haylen::math::Vec2 point : placed.back()) {
            EXPECT_TRUE(point.x >= 0.0F && point.x <= 600.0F && point.y >= 0.0F && point.y <= 400.0F);
        }
    }

    for (std::size_t first = 0; first < placed.size(); ++first) {
        for (std::size_t second = first + 1; second < placed.size(); ++second) {
            EXPECT_FALSE(overlaps(placed[first], placed[second])) << first << " " << second;
        }
    }
}

// A map without room for everything places what fits and counts what it left out of each kind, shared among the kinds when shuffled and taken from the last kinds when listed.
TEST_F(Placement2DTest, PlacesWhatFitsAndCountsWhatItLeavesOut) {
    Placement2D::Options options{.area = {0.0F, 0.0F, 200.0F, 200.0F}};
    options.kinds.push_back({.count = 40, .footprint = {.radius = 20.0F}});
    options.kinds.push_back({.count = 40, .footprint = {.radius = 20.0F}});
    haylen::math::Random random(11);
    const Placement2D::Result shuffled = Placement2D::place(options, random);
    EXPECT_LT(shuffled.entities.size(), 80U);
    EXPECT_EQ(shuffled.entities.size() + shuffled.missing[0] + shuffled.missing[1], 80U);
    EXPECT_GT(shuffled.missing[0], 0U);
    EXPECT_GT(shuffled.missing[1], 0U);

    options.order = Placement2D::Order::Listed;
    options.kinds[0].count = 3;
    const Placement2D::Result listed = Placement2D::place(options, random);
    EXPECT_EQ(listed.missing[0], 0U);
    EXPECT_GT(listed.missing[1], 0U);
    EXPECT_EQ(listed.entities.front().kind, 0U);
}

TEST_F(Placement2DTest, RejectsOptionsThatCannotPlace) {
    haylen::math::Random random(1);
    EXPECT_THROW(static_cast<void>(Placement2D::place({.area = {0.0F, 0.0F, 0.0F, 10.0F}}, random)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Placement2D::place({.area = {0.0F, 0.0F, 10.0F, 10.0F}, .attempts = 0}, random)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Placement2D::place({.area = {0.0F, 0.0F, 10.0F, 10.0F}, .attempts = 1001}, random)), std::invalid_argument);

    Placement2D::Options options{.area = {0.0F, 0.0F, 10.0F, 10.0F}};
    options.kinds.push_back({.count = 1, .footprint = {.radius = 0.0F}});
    EXPECT_THROW(static_cast<void>(Placement2D::place(options, random)), std::invalid_argument);
    options.kinds[0].footprint = {.kind = Placement2D::Shape::Kind::Polygon, .points = {{0.0F, 0.0F}, {1.0F, 1.0F}}};
    EXPECT_THROW(static_cast<void>(Placement2D::place(options, random)), std::invalid_argument);
    options.kinds[0].footprint = {.radius = 1.0F};
    options.kinds[0].spacing = -1.0F;
    EXPECT_THROW(static_cast<void>(Placement2D::place(options, random)), std::invalid_argument);
    options.kinds[0].spacing = 0.0F;
    options.kinds[0].count = Placement2D::kMaxEntities + 1;
    EXPECT_THROW(static_cast<void>(Placement2D::place(options, random)), std::invalid_argument);
}

} // namespace haylen::procedural2d
