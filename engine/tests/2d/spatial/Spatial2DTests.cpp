#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

#include "haylen/2d/spatial/AabbTree2D.hpp"
#include "haylen/2d/spatial/HashGrid2D.hpp"
#include "haylen/2d/spatial/KdTree2D.hpp"
#include "haylen/2d/spatial/QuadTree2D.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Raycast2D.hpp"

namespace haylen::spatial2d {

using Ids = std::vector<std::uint64_t>;

TEST(HashGrid2DTest, SparseEntriesKeepQueriesProportionalToTheEntries) {
    HashGrid2D hash(1.0F);
    hash.set(1, {0.0F, 0.0F, 1.0F, 1.0F});
    hash.set(2, {1e8F, 1e8F, 1.0F, 1.0F});

    // The areas span far more cells than any grid could visit, and the nearest point lies hundreds of millions of cells from both entries.
    Ids ids;
    hash.query({-1e9F, -1e9F, 2e9F, 2e9F}, ids);
    EXPECT_EQ(ids, (Ids{1, 2}));
    hash.query({-3e38F, -3e38F, 3e38F, 3e38F}, ids);
    EXPECT_EQ(ids, (Ids{1}));
    hash.queryCircle({{5e7F, 5e7F}, 1e8F}, ids);
    EXPECT_EQ(ids, (Ids{1, 2}));
    hash.queryPoint({1e30F, 0.0F}, ids);
    EXPECT_TRUE(ids.empty());

    std::vector<spatial::Neighbor> neighbors;
    hash.nearest({5e8F, 5e8F}, 1, std::numeric_limits<float>::infinity(), neighbors);
    ASSERT_EQ(neighbors.size(), 1U);
    EXPECT_EQ(neighbors[0].id, 2U);
    hash.nearest({3e38F, 0.0F}, 2, 1000.0F, neighbors);
    EXPECT_TRUE(neighbors.empty());
    hash.nearest({-3e38F, 0.0F}, 2, std::numeric_limits<float>::infinity(), neighbors);
    EXPECT_EQ(neighbors.size(), 2U);

    // Rays across the empty cells between the entries test the entries instead of walking the cells.
    std::vector<SpatialRayHit2D> hits;
    hash.raycast(haylen::math::Ray2D::between({-10.0F, 0.5F}, {2e8F, 0.5F}), 0, hits);
    ASSERT_EQ(hits.size(), 1U);
    EXPECT_EQ(hits[0].id, 1U);
    EXPECT_FLOAT_EQ(hits[0].hit.distance, 10.0F);
    hash.raycast(haylen::math::Ray2D{{-10.0F, -10.0F}, haylen::math::Vec2{1.0F, 1.0F}.getNormalized()}, 0, hits);
    ASSERT_EQ(hits.size(), 2U);
    EXPECT_EQ(hits[0].id, 1U);
    EXPECT_EQ(hits[1].id, 2U);
}

TEST(HashGrid2DTest, RejectsEntriesTooLargeOrTooFarForTheCells) {
    HashGrid2D hash(1.0F);
    EXPECT_THROW(hash.set(1, {0.0F, 0.0F, 1e6F, 1e6F}), std::invalid_argument);
    EXPECT_THROW(hash.set(1, {1e12F, 0.0F, 1.0F, 1.0F}), std::invalid_argument);
    EXPECT_THROW(hash.set(1, {3e38F, 0.0F, 3e38F, 1.0F}), std::invalid_argument);
    EXPECT_FALSE(hash.contains(1));

    hash.set(1, {0.0F, 0.0F, 255.0F, 255.0F});
    EXPECT_EQ(hash.size(), 1U);
}

TEST(HashGrid2DTest, CastsEndlessRaysAndRejectsInvalidCellSizes) {
    EXPECT_THROW(HashGrid2D(0.0F), std::invalid_argument);
    EXPECT_THROW(HashGrid2D{std::numeric_limits<float>::infinity()}, std::invalid_argument);

    // Rays only travel across the cells that ever held entries, so a ray without an end still stops.
    HashGrid2D hash(4.0F);
    hash.set(1, {0.0F, 0.0F, 2.0F, 2.0F});
    std::vector<SpatialRayHit2D> hits;
    hash.raycast(haylen::math::Ray2D{{-10.0F, 1.0F}, {1.0F, 0.0F}}, 0, hits);
    ASSERT_EQ(hits.size(), 1U);
    EXPECT_FLOAT_EQ(hits[0].hit.distance, 10.0F);
    hash.raycast(haylen::math::Ray2D{{-10.0F, 100.0F}, {1.0F, 0.0F}}, 0, hits);
    EXPECT_TRUE(hits.empty());
    EXPECT_EQ(hash.getCellSize(), 4.0F);
}

TEST(QuadTree2DTest, SplitsFullQuadrantsAndMergesEmptyOnes) {
    QuadTree2D tree({0.0F, 0.0F, 100.0F, 100.0F}, {.maxEntries = 2, .maxDepth = 3});
    EXPECT_EQ(tree.getBounds(), (haylen::math::Rect2D{0.0F, 0.0F, 100.0F, 100.0F}));
    EXPECT_EQ(tree.getNodeCount(), 1U);
    tree.set(1, {10.0F, 10.0F, 1.0F, 1.0F});
    tree.set(2, {12.0F, 12.0F, 1.0F, 1.0F});
    tree.set(3, {80.0F, 80.0F, 1.0F, 1.0F});
    EXPECT_EQ(tree.getNodeCount(), 5U);

    // Entries crowded in one corner keep splitting down to the depth limit.
    tree.set(4, {11.0F, 11.0F, 1.0F, 1.0F});
    EXPECT_GT(tree.getNodeCount(), 5U);
    EXPECT_TRUE(tree.remove(4));
    EXPECT_TRUE(tree.remove(1));
    EXPECT_EQ(tree.getNodeCount(), 1U);

    // An entry across the middle stays at the root, and one outside the area too.
    tree.set(5, {45.0F, 45.0F, 10.0F, 10.0F});
    tree.set(6, {500.0F, 500.0F, 1.0F, 1.0F});
    Ids ids;
    tree.queryPoint({500.0F, 500.0F}, ids);
    EXPECT_EQ(ids, (Ids{6}));

    EXPECT_THROW(QuadTree2D({0.0F, 0.0F, 0.0F, 10.0F}), std::invalid_argument);
    EXPECT_THROW(QuadTree2D({0.0F, 0.0F, 10.0F, 10.0F}, {.maxEntries = 0}), std::invalid_argument);
}

TEST(QuadTree2DTest, StopsSplittingCoincidentEntriesAtTheDepthLimit) {
    QuadTree2D tree({0.0F, 0.0F, 100.0F, 100.0F}, {.maxEntries = 1, .maxDepth = QuadTree2D::kMaxDepth});
    for (std::uint64_t id = 1; id <= 3; ++id) {
        tree.set(id, {10.0F, 10.0F, 0.0F, 0.0F});
    }

    EXPECT_EQ(tree.getNodeCount(), 1U + 4U * 16U);
    Ids ids;
    tree.queryPoint({10.0F, 10.0F}, ids);
    EXPECT_EQ(ids, (Ids{1, 2, 3}));

    // Deeper limits are refused, since entries at one spot would split down to them.
    EXPECT_THROW(QuadTree2D({0.0F, 0.0F, 10.0F, 10.0F}, {.maxDepth = 17}), std::invalid_argument);
    EXPECT_THROW(QuadTree2D({0.0F, 0.0F, 10.0F, 10.0F}, {.maxDepth = 1000000}), std::invalid_argument);
}

TEST(AabbTree2DTest, StaysBalancedAndSkipsSmallMoves) {
    AabbTree2D tree(5.0F);
    EXPECT_EQ(tree.getMargin(), 5.0F);
    EXPECT_EQ(tree.getHeight(), 0);

    for (std::uint64_t id = 0; id < 1024; ++id) {
        // Entries added in sorted order are the worst case for an unbalanced tree.
        tree.set(id, {static_cast<float>(id) * 10.0F, 0.0F, 5.0F, 5.0F});
    }

    EXPECT_LE(tree.getHeight(), 20);

    tree.set(3, {32.0F, 2.0F, 5.0F, 5.0F});
    EXPECT_EQ(tree.getBounds(3), (haylen::math::Rect2D{32.0F, 2.0F, 5.0F, 5.0F}));
    Ids ids;
    tree.queryPoint({36.0F, 6.0F}, ids);
    EXPECT_EQ(ids, (Ids{3}));

    for (std::uint64_t id = 0; id < 1024; id += 2) {
        tree.remove(id);
    }

    EXPECT_LE(tree.getHeight(), 20);
    EXPECT_THROW(AabbTree2D(-1.0F), std::invalid_argument);

    // Every box of a crowd that starts at one spot is the same, so no place in the tree is smaller than another.
    tree.clear();
    for (std::uint64_t id = 0; id < 1024; ++id) {
        tree.set(id, {100.0F, 100.0F, 5.0F, 5.0F});
    }

    EXPECT_LE(tree.getHeight(), 20);
}

TEST(AabbTree2DTest, WithoutAMarginFindsWhatTouchesTheEdgesOfItsBoxes) {
    AabbTree2D tree(0.0F);
    std::vector<haylen::math::Vec2> points;
    haylen::math::Random random(11);
    for (std::uint64_t id = 0; id < 200; ++id) {
        points.push_back({random.range(-40.0F, 40.0F), random.range(-40.0F, 40.0F)});
        tree.set(id, {points.back().x, points.back().y, 0.0F, 0.0F});
    }

    std::vector<std::uint64_t> ids;
    for (std::uint64_t id = 0; id < points.size(); ++id) {
        tree.queryPoint(points[id], ids);
        EXPECT_EQ(ids, std::vector<std::uint64_t>{id});
    }
}

TEST(KdTree2DTest, FindsNearestPointsLikeTestingEveryEntry) {
    KdTree2D tree;
    haylen::math::Random random(7);
    std::vector<std::pair<std::uint64_t, haylen::math::Vec2>> points;
    for (std::uint64_t id = 1; id <= 500; ++id) {
        points.emplace_back(id, haylen::math::Vec2{random.range(-100.0F, 100.0F), random.range(-100.0F, 100.0F)});
        tree.set(id, points.back().second);
    }

    std::vector<spatial::Neighbor> neighbors;
    EXPECT_FALSE(tree.isBuilt());
    EXPECT_THROW(tree.nearest({0.0F, 0.0F}, 1, 10.0F, neighbors), std::logic_error);
    tree.build();
    EXPECT_TRUE(tree.isBuilt());

    for (int probe = 0; probe < 50; ++probe) {
        const haylen::math::Vec2 point{random.range(-120.0F, 120.0F), random.range(-120.0F, 120.0F)};
        tree.nearest(point, 5, std::numeric_limits<float>::infinity(), neighbors);
        std::vector<spatial::Neighbor> expected;
        for (const auto& [id, position] : points) {
            expected.push_back({.id = id, .distance = haylen::math::Vec2::distance(point, position)});
        }

        std::ranges::sort(expected, [](const auto& lhs, const auto& rhs) { return lhs < rhs; });
        expected.resize(5);
        ASSERT_EQ(neighbors.size(), 5U);

        for (std::size_t index = 0; index < 5; ++index) {
            EXPECT_EQ(neighbors[index].id, expected[index].id);
        }

        Ids ids;
        tree.queryCircle({point, 20.0F}, ids);
        Ids inside;
        for (const auto& [id, position] : points) {
            if (haylen::math::Vec2::distance(point, position) <= 20.0F) {
                inside.push_back(id);
            }
        }

        std::ranges::sort(inside);
        EXPECT_EQ(ids, inside);
    }
}

TEST(KdTree2DTest, TreatsEntriesWithRadiusAsCircles) {
    KdTree2D tree;
    tree.set(1, {50.0F, 0.0F}, 10.0F);
    tree.set(2, {100.0F, 0.0F}, 5.0F);
    tree.set(3, {0.0F, 80.0F});
    tree.build();
    const std::optional<haylen::math::Circle2D> circle = tree.getCircle(1);
    ASSERT_TRUE(circle.has_value());
    EXPECT_EQ(circle->center, (haylen::math::Vec2{50.0F, 0.0F}));
    EXPECT_EQ(circle->radius, 10.0F);
    EXPECT_EQ(tree.size(), 3U);

    std::vector<SpatialRayHit2D> hits;
    tree.raycast(haylen::math::Ray2D::between({0.0F, 0.0F}, {200.0F, 0.0F}), 0, hits);
    ASSERT_EQ(hits.size(), 2U);
    EXPECT_EQ(hits[0].id, 1U);
    EXPECT_FLOAT_EQ(hits[0].hit.distance, 40.0F);
    EXPECT_FLOAT_EQ(hits[1].hit.distance, 95.0F);
    tree.raycast(haylen::math::Ray2D{{0.0F, 0.0F}, {1.0F, 0.0F}}, 1, hits);
    EXPECT_EQ(hits.size(), 1U);

    Ids ids;
    tree.queryPoint({55.0F, 5.0F}, ids);
    EXPECT_EQ(ids, (Ids{1}));
    tree.query({0.0F, 75.0F, 5.0F, 10.0F}, ids);
    EXPECT_EQ(ids, (Ids{3}));

    std::vector<spatial::Neighbor> neighbors;
    tree.nearest({70.0F, 0.0F}, 1, 100.0F, neighbors);
    EXPECT_EQ(neighbors.front().id, 1U);
    EXPECT_FLOAT_EQ(neighbors.front().distance, 10.0F);
    EXPECT_THROW(tree.nearest({std::nanf(""), 0.0F}, 1, 100.0F, neighbors), std::invalid_argument);

    EXPECT_TRUE(tree.remove(1));
    EXPECT_FALSE(tree.remove(1));
    EXPECT_THROW(tree.queryPoint({0.0F, 0.0F}, ids), std::logic_error);
    EXPECT_THROW(tree.set(4, {0.0F, 0.0F}, -1.0F), std::invalid_argument);
    tree.clear();
    EXPECT_TRUE(tree.isBuilt());
    EXPECT_FALSE(tree.contains(2));
}

// Builds each structure under test and checks that it answers like the reference.
template <typename Structure> class SpatialStructure2DTest : public ::testing::Test {
  public:
    // GoogleTest names each run of the suite after its structure through the static function "GetName" of this generator.
    struct Names {
        template <typename Type> static std::string GetName(int) {
            if constexpr (std::is_same_v<Type, HashGrid2D>) {
                return "HashGrid2D";
            } else if constexpr (std::is_same_v<Type, QuadTree2D>) {
                return "QuadTree";
            } else {
                static_assert(std::is_same_v<Type, AabbTree2D>);
                return "AabbTree2D";
            }
        }
    };

  protected:
    // Answers every query by testing every entry, which the structures must match exactly.
    struct Reference {
        std::vector<std::pair<std::uint64_t, haylen::math::Rect2D>> entries;

        void set(std::uint64_t id, const haylen::math::Rect2D& bounds) {
            std::erase_if(entries, [id](const auto& entry) { return entry.first == id; });
            entries.emplace_back(id, bounds);
        }

        [[nodiscard]] Ids query(const haylen::math::Rect2D& area) const {
            Ids ids;
            for (const auto& [id, bounds] : entries) {
                if (bounds.getLeft() <= area.getRight() && area.getLeft() <= bounds.getRight() && bounds.getTop() <= area.getBottom() && area.getTop() <= bounds.getBottom()) {
                    ids.push_back(id);
                }
            }

            std::ranges::sort(ids);
            return ids;
        }

        [[nodiscard]] Ids queryCircle(haylen::math::Vec2 center, float radius) const {
            Ids ids;
            for (const auto& [id, bounds] : entries) {
                if (haylen::math::Vec2::distanceSquared(bounds.clamp(center), center) <= radius * radius) {
                    ids.push_back(id);
                }
            }

            std::ranges::sort(ids);
            return ids;
        }

        [[nodiscard]] std::vector<SpatialRayHit2D> raycast(const haylen::math::Ray2D& ray, std::size_t limit) const {
            std::vector<SpatialRayHit2D> hits;
            for (const auto& [id, bounds] : entries) {
                if (const std::optional<haylen::math::RayHit2D> hit = haylen::math::Raycast2D::rect(ray, bounds)) {
                    hits.push_back({.id = id, .hit = *hit});
                }
            }

            std::ranges::sort(hits, [](const auto& lhs, const auto& rhs) { return lhs.hit.distance != rhs.hit.distance ? lhs.hit.distance < rhs.hit.distance : lhs.id < rhs.id; });

            if (limit > 0 && hits.size() > limit) {
                hits.resize(limit);
            }

            return hits;
        }

        [[nodiscard]] std::vector<spatial::Neighbor> nearest(haylen::math::Vec2 point, std::size_t count, float maxDistance) const {
            std::vector<spatial::Neighbor> neighbors;
            for (const auto& [id, bounds] : entries) {
                const float distance = std::sqrt(haylen::math::Vec2::distanceSquared(bounds.clamp(point), point));
                if (distance <= maxDistance) {
                    neighbors.push_back({.id = id, .distance = distance});
                }
            }

            std::ranges::sort(neighbors, [](const auto& lhs, const auto& rhs) { return lhs < rhs; });

            if (neighbors.size() > count) {
                neighbors.resize(count);
            }

            return neighbors;
        }
    };

    [[nodiscard]] static Structure makeStructure();

    [[nodiscard]] static haylen::math::Rect2D randomBounds(haylen::math::Random& random) {
        // Some entries fall outside the quadtree area and some have no size, which every structure must handle.
        return {random.range(-500.0F, 500.0F), random.range(-500.0F, 500.0F), random.chance(0.2F) ? 0.0F : random.range(0.0F, 40.0F), random.chance(0.2F) ? 0.0F : random.range(0.0F, 40.0F)};
    }

    static void expectSameAnswers(const Structure& structure, const Reference& reference, haylen::math::Random& random) {
        Ids ids;
        std::vector<SpatialRayHit2D> hits;
        std::vector<spatial::Neighbor> neighbors;
        for (int probe = 0; probe < 40; ++probe) {
            const haylen::math::Rect2D area = randomBounds(random).expanded(random.range(0.0F, 60.0F));
            structure.query(area, ids);
            EXPECT_EQ(ids, reference.query(area));

            const haylen::math::Vec2 point{random.range(-550.0F, 550.0F), random.range(-550.0F, 550.0F)};
            const float radius = random.range(0.0F, 120.0F);
            structure.queryCircle({point, radius}, ids);
            EXPECT_EQ(ids, reference.queryCircle(point, radius));
            structure.queryPoint(point, ids);
            EXPECT_EQ(ids, reference.query({point.x, point.y, 0.0F, 0.0F}));

            const haylen::math::Ray2D ray = haylen::math::Ray2D::between(point, {random.range(-550.0F, 550.0F), random.range(-550.0F, 550.0F)});
            const std::size_t limit = static_cast<std::size_t>(random.range(0, 3));
            structure.raycast(ray, limit, hits);
            const std::vector<SpatialRayHit2D> expectedHits = reference.raycast(ray, limit);
            ASSERT_EQ(hits.size(), expectedHits.size());

            for (std::size_t index = 0; index < hits.size(); ++index) {
                EXPECT_EQ(hits[index].id, expectedHits[index].id);
                EXPECT_EQ(hits[index].hit.distance, expectedHits[index].hit.distance);
                EXPECT_EQ(hits[index].hit.normal, expectedHits[index].hit.normal);
            }

            // Small counts stop early, and a count of every entry ranks the whole structure.
            const std::size_t count = probe % 10 == 0 ? reference.entries.size() : static_cast<std::size_t>(random.range(1, 6));
            const float maxDistance = random.chance(0.5F) ? std::numeric_limits<float>::infinity() : random.range(0.0F, 200.0F);
            structure.nearest(point, count, maxDistance, neighbors);
            const std::vector<spatial::Neighbor> expectedNeighbors = reference.nearest(point, count, maxDistance);
            ASSERT_EQ(neighbors.size(), expectedNeighbors.size());

            for (std::size_t index = 0; index < neighbors.size(); ++index) {
                EXPECT_EQ(neighbors[index].id, expectedNeighbors[index].id);
                EXPECT_EQ(neighbors[index].distance, expectedNeighbors[index].distance);
            }
        }

        const haylen::math::Rect2D everything{-1000.0F, -1000.0F, 2000.0F, 2000.0F};
        structure.query(everything, ids);
        EXPECT_EQ(ids, reference.query(everything));
    }
};

template <> HashGrid2D SpatialStructure2DTest<HashGrid2D>::makeStructure() {
    return HashGrid2D(24.0F);
}

template <> QuadTree2D SpatialStructure2DTest<QuadTree2D>::makeStructure() {
    return QuadTree2D({-400.0F, -400.0F, 800.0F, 800.0F}, {.maxEntries = 4, .maxDepth = 6});
}

template <> AabbTree2D SpatialStructure2DTest<AabbTree2D>::makeStructure() {
    return AabbTree2D(3.0F);
}

using SpatialStructures = ::testing::Types<HashGrid2D, QuadTree2D, AabbTree2D>;

TYPED_TEST_SUITE(SpatialStructure2DTest, SpatialStructures, SpatialStructure2DTest<HashGrid2D>::Names);

TYPED_TEST(SpatialStructure2DTest, AnswersLikeTestingEveryEntry) {
    TypeParam structure = TestFixture::makeStructure();
    typename TestFixture::Reference reference;
    haylen::math::Random random(42);
    for (std::uint64_t id = 1; id <= 300; ++id) {
        const haylen::math::Rect2D bounds = TestFixture::randomBounds(random);
        structure.set(id, bounds);
        reference.set(id, bounds);
    }

    EXPECT_EQ(structure.size(), 300U);
    TestFixture::expectSameAnswers(structure, reference, random);

    // Small moves stay in place, large moves travel, and removals leave the rest intact.
    for (std::uint64_t id = 1; id <= 300; id += 3) {
        const haylen::math::Rect2D bounds = id % 2 == 0 ? reference.entries[id - 1].second.translated({random.range(-2.0F, 2.0F), random.range(-2.0F, 2.0F)}) : TestFixture::randomBounds(random);
        structure.set(id, bounds);
        reference.set(id, bounds);
    }

    for (std::uint64_t id = 2; id <= 300; id += 4) {
        EXPECT_TRUE(structure.remove(id));
        std::erase_if(reference.entries, [id](const auto& entry) { return entry.first == id; });
    }

    EXPECT_FALSE(structure.remove(2));
    EXPECT_FALSE(structure.contains(2));
    EXPECT_TRUE(structure.contains(3));
    EXPECT_EQ(structure.size(), reference.entries.size());
    TestFixture::expectSameAnswers(structure, reference, random);

    structure.clear();
    Ids ids;
    structure.query({-1000.0F, -1000.0F, 2000.0F, 2000.0F}, ids);
    EXPECT_TRUE(ids.empty());
    EXPECT_EQ(structure.size(), 0U);
}

// Coins on the corners of the cells and rays from corner to corner, as in a world of tiles, meet where several cells do.
TYPED_TEST(SpatialStructure2DTest, HitsTheEntriesOnTheCornersOfItsCells) {
    TypeParam structure = TestFixture::makeStructure();
    typename TestFixture::Reference reference;
    haylen::math::Random random(7);
    const auto pickCorner = [&random] { return haylen::math::Vec2{static_cast<float>(random.range(-8, 8)), static_cast<float>(random.range(-8, 8))} * 24.0F; };
    for (std::uint64_t id = 1; id <= 100; ++id) {
        const haylen::math::Vec2 corner = pickCorner();
        structure.set(id, {corner.x, corner.y, 0.0F, 0.0F});
        reference.set(id, {corner.x, corner.y, 0.0F, 0.0F});
    }

    for (int probe = 0; probe < 200; ++probe) {
        const haylen::math::Ray2D ray = haylen::math::Ray2D::between(pickCorner(), pickCorner());
        std::vector<SpatialRayHit2D> hits;
        structure.raycast(ray, 0, hits);
        const std::vector<SpatialRayHit2D> expected = reference.raycast(ray, 0);
        EXPECT_TRUE(std::ranges::equal(hits, expected, {}, &SpatialRayHit2D::id, &SpatialRayHit2D::id));
    }
}

TYPED_TEST(SpatialStructure2DTest, CountsTouchingBoundsAndRejectsInvalidInput) {
    TypeParam structure = TestFixture::makeStructure();
    structure.set(7, {10.0F, 10.0F, 0.0F, 0.0F});
    structure.set(8, {30.0F, 0.0F, 10.0F, 10.0F});
    EXPECT_EQ(structure.getBounds(8), (haylen::math::Rect2D{30.0F, 0.0F, 10.0F, 10.0F}));
    EXPECT_FALSE(structure.getBounds(9).has_value());

    Ids ids;
    structure.queryPoint({10.0F, 10.0F}, ids);
    EXPECT_EQ(ids, (Ids{7}));
    structure.query({0.0F, 0.0F, 10.0F, 10.0F}, ids);
    EXPECT_EQ(ids, (Ids{7}));
    structure.queryCircle({{25.0F, 5.0F}, 5.0F}, ids);
    EXPECT_EQ(ids, (Ids{8}));
    structure.queryCircle({{25.0F, 5.0F}, 4.9F}, ids);
    EXPECT_TRUE(ids.empty());

    std::vector<SpatialRayHit2D> hits;
    structure.raycast(haylen::math::Ray2D::between({0.0F, 5.0F}, {100.0F, 5.0F}), 0, hits);
    ASSERT_EQ(hits.size(), 1U);
    EXPECT_EQ(hits[0].id, 8U);
    EXPECT_EQ(hits[0].hit.normal, (haylen::math::Vec2{-1.0F, 0.0F}));
    EXPECT_FLOAT_EQ(hits[0].hit.distance, 30.0F);

    EXPECT_THROW(structure.set(1, {0.0F, 0.0F, -1.0F, 1.0F}), std::invalid_argument);
    EXPECT_THROW(structure.set(1, {std::nanf(""), 0.0F, 1.0F, 1.0F}), std::invalid_argument);
    EXPECT_THROW(structure.queryCircle({{0.0F, 0.0F}, -1.0F}, ids), std::invalid_argument);
    std::vector<spatial::Neighbor> neighbors;
    EXPECT_THROW(structure.nearest({0.0F, 0.0F}, 1, -1.0F, neighbors), std::invalid_argument);
    EXPECT_THROW(structure.nearest({std::nanf(""), 0.0F}, 1, 10.0F, neighbors), std::invalid_argument);
    EXPECT_THROW(structure.nearest({0.0F, std::numeric_limits<float>::infinity()}, 1, 10.0F, neighbors), std::invalid_argument);
    EXPECT_EQ(structure.size(), 2U);
}

} // namespace haylen::spatial2d
