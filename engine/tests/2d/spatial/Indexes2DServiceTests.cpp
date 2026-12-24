#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <string>

#include "haylen/2d/spatial/Indexes2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/math/Rect2D.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::spatial2d {

// Plugins of every language make, fill and query the spatial indexes of 2D by their handles through `haylen.spatial2d.Indexes2D`.
class Indexes2DServiceTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.frames(1);
        indexes = fixture.engine().getClient<Indexes2DClient>();
        lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    }

    [[nodiscard]] static Indexes2DClient::Options optionsOf(Indexes2DClient::Structure structure) {
        return {.structure = structure, .margin = 1.0F, .cellSize = 16.0F, .bounds = {-100.0F, -100.0F, 200.0F, 200.0F}, .maxEntries = 4, .maxDepth = 6, .next = nullptr};
    }

    // The ids that a query writes, joined by commas.
    [[nodiscard]] std::string entriesIn(HaylenHandle index, math::Rect2D area) const {
        std::string ids;
        indexes.query(index, area, HaylenSink{.write = &Indexes2DServiceTest::collectEntry, .user = &ids});
        return ids;
    }

    [[nodiscard]] std::string entriesAround(HaylenHandle index, math::Vec2 center, float radius) const {
        std::string ids;
        indexes.queryCircle(index, center, radius, HaylenSink{.write = &Indexes2DServiceTest::collectEntry, .user = &ids});
        return ids;
    }

    [[nodiscard]] std::string entriesAt(HaylenHandle index, math::Vec2 point) const {
        std::string ids;
        indexes.queryPoint(index, point, HaylenSink{.write = &Indexes2DServiceTest::collectEntry, .user = &ids});
        return ids;
    }

    // The ids that a ray hits, each with the distance of its hit.
    [[nodiscard]] std::string hitsAlong(HaylenHandle index, math::Vec2 from, math::Vec2 to) const {
        std::string hits;
        indexes.raycast(index, from, to, 0, HaylenSink{.write = &Indexes2DServiceTest::collectHit, .user = &hits});
        return hits;
    }

    [[nodiscard]] std::string neighborsOf(HaylenHandle index, math::Vec2 point, std::uint32_t count) const {
        std::string ids;
        indexes.nearest(index, point, count, 1000.0F, HaylenSink{.write = &Indexes2DServiceTest::collectNeighbor, .user = &ids});
        return ids;
    }

    // The result that a call fails with, or `HAYLEN_RESULT_OK` for a call that worked.
    [[nodiscard]] static HaylenResult resultOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }

    static void collectEntry(void* user, const void* item) {
        const Indexes2DClient::Entry entry = Indexes2DClient::Entry::fromC(*static_cast<const HaylenSpatial2DIndexes2DEntry*>(item));
        auto& ids = *static_cast<std::string*>(user);
        ids += (ids.empty() ? "" : ",") + std::to_string(entry.id);
    }

    // Keeps the ids that a query writes, asks the index again as the first one comes and then releases it.
    struct NestedQuery {
        Indexes2DClient indexes;
        HaylenHandle index = 0;
        std::string ids{};
        std::string nested{};
    };

    static void queryAgain(void* user, const void* item) {
        auto& query = *static_cast<NestedQuery*>(user);
        if (query.ids.empty()) {
            query.indexes.query(query.index, {30.0F, 0.0F, 70.0F, 10.0F}, HaylenSink{.write = &Indexes2DServiceTest::collectEntry, .user = &query.nested});
            query.indexes.release(query.index);
        }

        collectEntry(&query.ids, item);
    }

    static void collectHit(void* user, const void* item) {
        const Indexes2DClient::Hit hit = Indexes2DClient::Hit::fromC(*static_cast<const HaylenSpatial2DIndexes2DHit*>(item));
        auto& hits = *static_cast<std::string*>(user);
        hits += (hits.empty() ? "" : ",") + std::to_string(hit.id) + "@" + std::to_string(static_cast<int>(hit.distance));
    }

    static void collectNeighbor(void* user, const void* item) {
        const Indexes2DClient::Neighbor neighbor = Indexes2DClient::Neighbor::fromC(*static_cast<const HaylenSpatial2DIndexes2DNeighbor*>(item));
        auto& ids = *static_cast<std::string*>(user);
        ids += (ids.empty() ? "" : ",") + std::to_string(neighbor.id);
    }

    test::EngineFixture fixture;
    Indexes2DClient indexes;
    core::LifetimesClient lifetimes;
};

TEST_F(Indexes2DServiceTest, EveryStructureOfBoxesAnswersTheSameQueries) {
    for (const Indexes2DClient::Structure structure : {Indexes2DClient::Structure::AabbTree, Indexes2DClient::Structure::HashGrid, Indexes2DClient::Structure::QuadTree}) {
        SCOPED_TRACE(static_cast<int>(structure));
        const HaylenHandle index = indexes.create(0, optionsOf(structure));
        indexes.set(index, 1, {0.0F, 0.0F, 10.0F, 10.0F});
        const std::array<std::uint64_t, 2> ids{2, 3};
        const std::array<HaylenRect, 2> bounds{HaylenRect{.x = 40.0F, .y = 0.0F, .width = 10.0F, .height = 10.0F}, HaylenRect{.x = 0.0F, .y = 40.0F, .width = 5.0F, .height = 5.0F}};
        indexes.setAll(index, ids, bounds);
        EXPECT_EQ(indexes.getCount(index), 3U);

        EXPECT_EQ(entriesIn(index, {-5.0F, -5.0F, 60.0F, 20.0F}), "1,2");
        EXPECT_EQ(entriesAround(index, {2.0F, 42.0F}, 1.0F), "3");
        EXPECT_EQ(entriesAt(index, {45.0F, 5.0F}), "2");
        EXPECT_EQ(hitsAlong(index, {-20.0F, 5.0F}, {80.0F, 5.0F}), "1@20,2@60");
        EXPECT_EQ(neighborsOf(index, {-1.0F, 41.0F}, 2), "3,1");

        EXPECT_TRUE(indexes.removeEntry(index, 2));
        EXPECT_FALSE(indexes.removeEntry(index, 2));
        EXPECT_EQ(entriesIn(index, {-5.0F, -5.0F, 60.0F, 20.0F}), "1");
        EXPECT_EQ(resultOf([&] { indexes.setCircle(index, 4, {0.0F, 0.0F}, 1.0F); }), HAYLEN_RESULT_INVALID);
        EXPECT_EQ(resultOf([&] { indexes.setAll(index, ids, std::span(bounds).first(1)); }), HAYLEN_RESULT_INVALID);

        indexes.clear(index);
        EXPECT_EQ(indexes.getCount(index), 0U);
        indexes.release(index);
        EXPECT_EQ(resultOf([&] { static_cast<void>(indexes.getCount(index)); }), HAYLEN_RESULT_STALE);
    }
}

TEST_F(Indexes2DServiceTest, AnswersAQueryWholeWhileItsSinkAsksAgainAndReleasesTheIndex) {
    NestedQuery query{.indexes = indexes, .index = indexes.create(0, optionsOf(Indexes2DClient::Structure::AabbTree))};
    for (std::uint64_t id = 1; id <= 3; ++id) {
        indexes.set(query.index, id, {static_cast<float>(id - 1) * 40.0F, 0.0F, 10.0F, 10.0F});
    }

    indexes.query(query.index, {-5.0F, 0.0F, 60.0F, 10.0F}, HaylenSink{.write = &Indexes2DServiceTest::queryAgain, .user = &query});
    EXPECT_EQ(query.nested, "2,3");
    EXPECT_EQ(query.ids, "1,2");
}

TEST_F(Indexes2DServiceTest, AKdTreeOfCirclesAnswersOnceItIsBuilt) {
    const HaylenHandle tree = indexes.create(0, optionsOf(Indexes2DClient::Structure::KdTree));
    indexes.setCircle(tree, 1, {0.0F, 0.0F}, 2.0F);
    indexes.setCircle(tree, 2, {30.0F, 0.0F}, 0.0F);
    EXPECT_EQ(resultOf([&] { static_cast<void>(entriesAt(tree, {0.0F, 0.0F})); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { indexes.set(tree, 3, {0.0F, 0.0F, 1.0F, 1.0F}); }), HAYLEN_RESULT_INVALID);

    indexes.build(tree);
    EXPECT_EQ(entriesAt(tree, {1.0F, 1.0F}), "1");
    EXPECT_EQ(neighborsOf(tree, {28.0F, 0.0F}, 1), "2");
}

TEST_F(Indexes2DServiceTest, RefusesWrongOptionsAndEndsAnIndexWithItsOwner) {
    Indexes2DClient::Options grid = optionsOf(Indexes2DClient::Structure::HashGrid);
    grid.cellSize = 0.0F;
    EXPECT_EQ(resultOf([&] { static_cast<void>(indexes.create(0, grid)); }), HAYLEN_RESULT_INVALID);
    Indexes2DClient::Options quadrants = optionsOf(Indexes2DClient::Structure::QuadTree);
    quadrants.maxEntries = 0;
    EXPECT_EQ(resultOf([&] { static_cast<void>(indexes.create(0, quadrants)); }), HAYLEN_RESULT_INVALID);

    const HaylenOwner owner = lifetimes.create({});
    const HaylenHandle index = indexes.create(owner, optionsOf(Indexes2DClient::Structure::AabbTree));
    lifetimes.end(owner);
    EXPECT_EQ(resultOf([&] { static_cast<void>(indexes.getCount(index)); }), HAYLEN_RESULT_STALE);
}

} // namespace haylen::spatial2d
