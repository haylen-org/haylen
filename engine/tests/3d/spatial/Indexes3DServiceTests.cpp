#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <string>

#include "haylen/3d/spatial/Indexes3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::spatial3d {

// Plugins of every language make, fill and query the spatial indexes of 3D by their handles through `haylen.spatial3d.Indexes3D`.
class Indexes3DServiceTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.frames(1);
        indexes = fixture.engine().getClient<Indexes3DClient>();
        lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    }

    [[nodiscard]] static Indexes3DClient::Options optionsOf(Indexes3DClient::Structure structure) {
        const math::Box3D region{.min = {-100.0F, -100.0F, -100.0F}, .max = {100.0F, 100.0F, 100.0F}};
        return {.structure = structure, .margin = 0.1F, .cellSize = 4.0F, .region = region, .maxEntries = 4, .maxDepth = 6, .looseness = 1.0F, .next = nullptr};
    }

    // The ids that a query writes, joined by commas.
    [[nodiscard]] std::string entriesIn(HaylenHandle index, const math::Box3D& area) const {
        std::string ids;
        indexes.query(index, area, HaylenSink{.write = &Indexes3DServiceTest::collectEntry, .user = &ids});
        return ids;
    }

    [[nodiscard]] std::string entriesAround(HaylenHandle index, math::Vec3 center, float radius) const {
        std::string ids;
        indexes.querySphere(index, center, radius, HaylenSink{.write = &Indexes3DServiceTest::collectEntry, .user = &ids});
        return ids;
    }

    [[nodiscard]] std::string entriesAt(HaylenHandle index, math::Vec3 point) const {
        std::string ids;
        indexes.queryPoint(index, point, HaylenSink{.write = &Indexes3DServiceTest::collectEntry, .user = &ids});
        return ids;
    }

    // The ids that a camera at the origin sees as it looks along negative `z`.
    [[nodiscard]] std::string entriesSeen(HaylenHandle index) const {
        const math::Mat4 projection = math::Mat4::perspective({.aspect = 1.0F, .nearPlane = 0.1F, .farPlane = 100.0F});
        const math::Mat4 view = math::Mat4::lookAt({0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, -1.0F});
        std::string ids;
        indexes.queryFrustum(index, projection * view, Indexes3DClient::DepthRange::ZeroToOne, HaylenSink{.write = &Indexes3DServiceTest::collectEntry, .user = &ids});
        return ids;
    }

    // The ids that a ray hits, each with the distance of its hit.
    [[nodiscard]] std::string hitsAlong(HaylenHandle index, math::Vec3 from, math::Vec3 to) const {
        std::string hits;
        indexes.raycast(index, from, to, 0, HaylenSink{.write = &Indexes3DServiceTest::collectHit, .user = &hits});
        return hits;
    }

    [[nodiscard]] std::string neighborsOf(HaylenHandle index, math::Vec3 point, std::uint32_t count) const {
        std::string ids;
        indexes.nearest(index, point, count, 1000.0F, HaylenSink{.write = &Indexes3DServiceTest::collectNeighbor, .user = &ids});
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
        const Indexes3DClient::Entry entry = Indexes3DClient::Entry::fromC(*static_cast<const HaylenSpatial3DIndexes3DEntry*>(item));
        auto& ids = *static_cast<std::string*>(user);
        ids += (ids.empty() ? "" : ",") + std::to_string(entry.id);
    }

    static void collectHit(void* user, const void* item) {
        const Indexes3DClient::Hit hit = Indexes3DClient::Hit::fromC(*static_cast<const HaylenSpatial3DIndexes3DHit*>(item));
        auto& hits = *static_cast<std::string*>(user);
        hits += (hits.empty() ? "" : ",") + std::to_string(hit.id) + "@" + std::to_string(static_cast<int>(hit.distance));
    }

    static void collectNeighbor(void* user, const void* item) {
        const Indexes3DClient::Neighbor neighbor = Indexes3DClient::Neighbor::fromC(*static_cast<const HaylenSpatial3DIndexes3DNeighbor*>(item));
        auto& ids = *static_cast<std::string*>(user);
        ids += (ids.empty() ? "" : ",") + std::to_string(neighbor.id);
    }

    test::EngineFixture fixture;
    Indexes3DClient indexes;
    core::LifetimesClient lifetimes;
};

TEST_F(Indexes3DServiceTest, EveryStructureOfBoxesAnswersTheSameQueries) {
    for (const Indexes3DClient::Structure structure : {Indexes3DClient::Structure::AabbTree, Indexes3DClient::Structure::HashGrid, Indexes3DClient::Structure::Octree}) {
        SCOPED_TRACE(static_cast<int>(structure));
        const HaylenHandle index = indexes.create(0, optionsOf(structure));
        indexes.set(index, 1, {.min = {-1.0F, -1.0F, -11.0F}, .max = {1.0F, 1.0F, -9.0F}});
        const std::array<std::uint64_t, 2> ids{2, 3};
        const std::array<HaylenBox3D, 2> bounds{HaylenBox3D{.min = {-1.0F, -1.0F, 9.0F}, .max = {1.0F, 1.0F, 11.0F}}, HaylenBox3D{.min = {49.0F, -1.0F, -11.0F}, .max = {51.0F, 1.0F, -9.0F}}};
        indexes.setAll(index, ids, bounds);
        EXPECT_EQ(indexes.getCount(index), 3U);

        EXPECT_EQ(entriesIn(index, {.min = {-5.0F, -5.0F, -20.0F}, .max = {5.0F, 5.0F, 20.0F}}), "1,2");
        EXPECT_EQ(entriesAround(index, {50.0F, 0.0F, -12.0F}, 1.5F), "3");
        EXPECT_EQ(entriesAt(index, {0.0F, 0.0F, 10.0F}), "2");
        EXPECT_EQ(entriesSeen(index), "1");
        EXPECT_EQ(hitsAlong(index, {0.0F, 0.0F, -30.0F}, {0.0F, 0.0F, 30.0F}), "1@19,2@39");
        EXPECT_EQ(neighborsOf(index, {0.0F, 0.0F, 7.0F}, 2), "2,1");

        EXPECT_TRUE(indexes.removeEntry(index, 2));
        EXPECT_FALSE(indexes.removeEntry(index, 2));
        EXPECT_EQ(entriesIn(index, {.min = {-5.0F, -5.0F, -20.0F}, .max = {5.0F, 5.0F, 20.0F}}), "1");
        EXPECT_EQ(resultOf([&] { indexes.setSphere(index, 4, {0.0F, 0.0F, 0.0F}, 1.0F); }), HAYLEN_RESULT_INVALID);
        EXPECT_EQ(resultOf([&] { indexes.setAll(index, ids, std::span(bounds).first(1)); }), HAYLEN_RESULT_INVALID);

        indexes.clear(index);
        EXPECT_EQ(indexes.getCount(index), 0U);
        indexes.release(index);
        EXPECT_EQ(resultOf([&] { static_cast<void>(indexes.getCount(index)); }), HAYLEN_RESULT_STALE);
    }
}

TEST_F(Indexes3DServiceTest, AKdTreeOfSpheresAnswersOnceItIsBuilt) {
    const HaylenHandle tree = indexes.create(0, optionsOf(Indexes3DClient::Structure::KdTree));
    indexes.setSphere(tree, 1, {0.0F, 0.0F, -10.0F}, 2.0F);
    indexes.setSphere(tree, 2, {30.0F, 0.0F, 0.0F}, 0.0F);
    EXPECT_EQ(resultOf([&] { static_cast<void>(entriesAt(tree, {0.0F, 0.0F, -10.0F})); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { indexes.set(tree, 3, {.min = {0.0F, 0.0F, 0.0F}, .max = {1.0F, 1.0F, 1.0F}}); }), HAYLEN_RESULT_INVALID);

    indexes.build(tree);
    EXPECT_EQ(entriesAt(tree, {1.0F, 1.0F, -10.0F}), "1");
    EXPECT_EQ(entriesSeen(tree), "1");
    EXPECT_EQ(neighborsOf(tree, {28.0F, 0.0F, 0.0F}, 1), "2");
}

TEST_F(Indexes3DServiceTest, RefusesWrongOptionsAndEndsAnIndexWithItsOwner) {
    Indexes3DClient::Options grid = optionsOf(Indexes3DClient::Structure::HashGrid);
    grid.cellSize = 0.0F;
    EXPECT_EQ(resultOf([&] { static_cast<void>(indexes.create(0, grid)); }), HAYLEN_RESULT_INVALID);
    Indexes3DClient::Options octree = optionsOf(Indexes3DClient::Structure::Octree);
    octree.looseness = 5.0F;
    EXPECT_EQ(resultOf([&] { static_cast<void>(indexes.create(0, octree)); }), HAYLEN_RESULT_INVALID);

    const HaylenOwner owner = lifetimes.create({});
    const HaylenHandle index = indexes.create(owner, optionsOf(Indexes3DClient::Structure::AabbTree));
    lifetimes.end(owner);
    EXPECT_EQ(resultOf([&] { static_cast<void>(indexes.getCount(index)); }), HAYLEN_RESULT_STALE);
}

} // namespace haylen::spatial3d
