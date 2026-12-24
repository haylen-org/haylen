#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/3d/navigation/NavVolume3D.hpp"
#include "haylen/3d/navigation/VolumeSearch3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/math/Geometry3D.hpp"
#include "haylen/math/Quat.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::navigation3d {

// Bakes small worlds into navigation volumes and checks what they answer: open space in large cells, paths that fly over and around walls and through gaps, swimmers that keep to the water, closed volumes, rays, partial paths, bakes on the job system and searches that allocate nothing once they grew.
class NavVolume3DTest : public ::testing::Test {
  protected:
    static void addBox(SourceGeometry3D& source, math::Vec3 center, math::Vec3 halfExtents) {
        source.addBox({.center = center, .rotation = math::Quat::identity(), .halfExtents = halfExtents});
    }

    // A floor of 40 meters with a wall across x = 0 that rises 10 meters.
    [[nodiscard]] static SourceGeometry3D walledRoom() {
        SourceGeometry3D source;
        addBox(source, {0.0F, -0.5F, 0.0F}, {20.0F, 0.5F, 20.0F});
        addBox(source, {0.0F, 5.0F, 0.0F}, {0.5F, 5.0F, 20.0F});
        return source;
    }

    [[nodiscard]] static NavVolume3D::Settings settings(math::Box3D bounds) {
        NavVolume3D::Settings value;
        value.cellSize = 0.5F;
        value.agentRadius = 0.5F;
        value.bounds = bounds;
        return value;
    }

    // Tells whether every point along the path lies in open space, sampled every few centimeters.
    [[nodiscard]] static bool keepsToOpenSpace(const NavVolume3D& volume, const NavVolume3D::Path& path) {
        NavVolume3D::QueryOptions exact;
        exact.searchExtents = {};
        for (std::size_t index = 1; index < path.points.size(); ++index) {
            const math::Vec3 from = path.points[index - 1];
            const math::Vec3 to = path.points[index];
            const int samples = static_cast<int>(math::Vec3::distance(from, to) / 0.05F) + 1;
            for (int sample = 0; sample <= samples; ++sample) {
                const math::Vec3 point = from + (to - from) * (static_cast<float>(sample) / static_cast<float>(samples));
                const std::optional<NavVolume3D::Location> found = volume.findNearest(point, exact);
                if (!found || math::Vec3::distance(found->position, point) > 0.01F) {
                    return false;
                }
            }
        }

        return true;
    }

    [[nodiscard]] static std::string errorOf(const auto& call) {
        try {
            call();
        } catch (const std::exception& exception) {
            return exception.what();
        }

        return {};
    }
};

TEST_F(NavVolume3DTest, KeepsOpenSkyInLargeCellsAndEveryCellClearOfTheGeometry) {
    SourceGeometry3D source;
    addBox(source, {0.0F, -0.5F, 0.0F}, {100.0F, 0.5F, 100.0F});
    addBox(source, {0.0F, 20.0F, 0.0F}, {4.0F, 20.0F, 4.0F});
    const NavVolume3D volume = NavVolume3D::build(source, settings({{-100.0F, 0.0F, -100.0F}, {100.0F, 50.0F, 100.0F}}));

    // The space holds 400 by 100 by 400 voxels, and only the voxels near the ground and the tower split.
    EXPECT_LT(volume.getCellCount(), std::size_t{100000});
    EXPECT_GT(volume.getCellCount(), std::size_t{1000});
    EXPECT_EQ(volume.getBounds(), (math::Box3D{{-100.0F, 0.0F, -100.0F}, {100.0F, 50.0F, 100.0F}}));

    // The inside of the tower stays open but cut off, so only the cells outside it count.
    const math::Box3D tower{{-4.0F, 0.0F, -4.0F}, {4.0F, 40.0F, 4.0F}};
    std::size_t large = 0;
    for (const NavVolume3D::Cell& cell : volume.getCells()) {
        if (tower.contains(cell.box)) {
            continue;
        }

        EXPECT_FALSE(math::Geometry3D::intersects(math::Triangle3D{{-100.0F, 0.0F, -100.0F}, {-100.0F, 0.0F, 100.0F}, {100.0F, 0.0F, 100.0F}}, cell.box.expanded(0.49F)));
        EXPECT_FALSE(cell.box.expanded(0.49F).intersects(tower));
        EXPECT_EQ(cell.area, NavVolume3D::kOpenArea);
        large += cell.box.getSize().x >= 16.0F ? 1U : 0U;
    }
    EXPECT_GT(large, std::size_t{100});
}

TEST_F(NavVolume3DTest, KeepsAnEmptySkyInAFewCellsWhateverItsSize) {
    NavVolume3D::Settings sky = settings({{0.0F, 0.0F, 0.0F}, {1001.0F, 199.0F, 777.0F}});
    sky.cellSize = 1.0F;
    const NavVolume3D volume = NavVolume3D::build(SourceGeometry3D{}, sky);

    // The cells at the largest sides end at the bounds instead of splitting down to voxels along them.
    EXPECT_LT(volume.getCellCount(), std::size_t{100});
    for (const NavVolume3D::Cell& cell : volume.getCells()) {
        EXPECT_TRUE(volume.getBounds().contains(cell.box));
    }

    const NavVolume3D::Path path = volume.findPath({1.0F, 1.0F, 1.0F}, {1000.0F, 198.0F, 776.0F});
    EXPECT_EQ(path.status, NavVolume3D::Path::Status::Complete);
    EXPECT_EQ(path.points.size(), 2U);
    const std::optional<math::RayHit3D> wall = volume.raycast({990.0F, 100.0F, 100.0F}, {1010.0F, 100.0F, 100.0F});
    ASSERT_TRUE(wall.has_value());
    EXPECT_NEAR(wall->point.x, 1001.0F, 1.0e-2F);
}

TEST_F(NavVolume3DTest, FliesStraightAcrossOpenSpace) {
    const NavVolume3D volume = NavVolume3D::build(walledRoom(), settings({{-20.0F, 0.0F, -20.0F}, {20.0F, 16.0F, 20.0F}}));

    const NavVolume3D::Path path = volume.findPath({-15.0F, 3.0F, -15.0F}, {-5.0F, 8.0F, 12.0F});
    ASSERT_EQ(path.status, NavVolume3D::Path::Status::Complete);
    ASSERT_EQ(path.points.size(), 2U);
    EXPECT_NEAR(path.length, math::Vec3::distance({-15.0F, 3.0F, -15.0F}, {-5.0F, 8.0F, 12.0F}), 1.0e-3F);
}

TEST_F(NavVolume3DTest, FliesOverTheWallWithTheRadiusOfTheAgentAboveIt) {
    const NavVolume3D volume = NavVolume3D::build(walledRoom(), settings({{-20.0F, 0.0F, -20.0F}, {20.0F, 16.0F, 20.0F}}));

    const NavVolume3D::Path path = volume.findPath({-10.0F, 3.0F, 0.0F}, {10.0F, 3.0F, 0.0F});
    ASSERT_EQ(path.status, NavVolume3D::Path::Status::Complete);
    EXPECT_TRUE(keepsToOpenSpace(volume, path));

    float highest = 0.0F;
    for (const math::Vec3 point : path.points) {
        highest = std::max(highest, point.y);
    }
    EXPECT_GE(highest, 10.5F);
    EXPECT_LE(highest, 12.0F);
    EXPECT_LT(path.length, 40.0F);

    // The raw corridor turns at a corner in every cell it crosses, which the smooth path skips.
    NavVolume3D::QueryOptions raw;
    raw.smooth = false;
    const NavVolume3D::Path corners = volume.findPath({-10.0F, 3.0F, 0.0F}, {10.0F, 3.0F, 0.0F}, raw);
    ASSERT_NE(corners.status, NavVolume3D::Path::Status::Outside);
    EXPECT_GT(corners.points.size(), path.points.size());
    EXPECT_GE(corners.length, path.length);
    EXPECT_TRUE(keepsToOpenSpace(volume, corners));
}

TEST_F(NavVolume3DTest, FliesThroughAGapInsteadOfOverACeiling) {
    // The wall reaches the ceiling everywhere but a gap of 3 meters around z = 10.
    SourceGeometry3D source;
    addBox(source, {0.0F, -0.5F, 0.0F}, {20.0F, 0.5F, 20.0F});
    addBox(source, {0.0F, 6.5F, 0.0F}, {20.0F, 0.5F, 20.0F});
    addBox(source, {0.0F, 3.0F, -5.75F}, {0.5F, 3.0F, 14.25F});
    addBox(source, {0.0F, 3.0F, 15.75F}, {0.5F, 3.0F, 4.25F});
    const NavVolume3D volume = NavVolume3D::build(source, settings({{-20.0F, 0.0F, -20.0F}, {20.0F, 6.0F, 20.0F}}));

    const NavVolume3D::Path path = volume.findPath({-10.0F, 3.0F, -10.0F}, {10.0F, 3.0F, -10.0F});
    ASSERT_EQ(path.status, NavVolume3D::Path::Status::Complete);
    EXPECT_TRUE(keepsToOpenSpace(volume, path));
    bool throughGap = false;
    for (const math::Vec3 point : path.points) {
        throughGap = throughGap || (std::fabs(point.x) <= 2.0F && point.z > 8.5F && point.z < 11.5F);
    }
    EXPECT_TRUE(throughGap);
}

TEST_F(NavVolume3DTest, EndsAPartialPathWhereAClosedRoomKeepsTheGoalOut) {
    SourceGeometry3D source;
    addBox(source, {0.0F, -0.5F, 0.0F}, {20.0F, 0.5F, 20.0F});
    // A hollow room of six walls around the point 10, 5, 0.
    addBox(source, {10.0F, 1.0F, 0.0F}, {4.0F, 0.5F, 4.0F});
    addBox(source, {10.0F, 9.0F, 0.0F}, {4.0F, 0.5F, 4.0F});
    addBox(source, {6.5F, 5.0F, 0.0F}, {0.5F, 4.5F, 4.0F});
    addBox(source, {13.5F, 5.0F, 0.0F}, {0.5F, 4.5F, 4.0F});
    addBox(source, {10.0F, 5.0F, -3.5F}, {4.0F, 4.5F, 0.5F});
    addBox(source, {10.0F, 5.0F, 3.5F}, {4.0F, 4.5F, 0.5F});
    const NavVolume3D volume = NavVolume3D::build(source, settings({{-20.0F, 0.0F, -20.0F}, {20.0F, 14.0F, 20.0F}}));

    const NavVolume3D::Path path = volume.findPath({-10.0F, 5.0F, 0.0F}, {10.0F, 5.0F, 0.0F});
    ASSERT_EQ(path.status, NavVolume3D::Path::Status::Partial);
    EXPECT_LT(path.points.back().x, 6.0F);
    EXPECT_NEAR(path.points.back().y, 5.0F, 0.5F);
    EXPECT_TRUE(keepsToOpenSpace(volume, path));
}

TEST_F(NavVolume3DTest, AnswersNothingForPointsFarFromOpenSpace) {
    const NavVolume3D volume = NavVolume3D::build(walledRoom(), settings({{-20.0F, 0.0F, -20.0F}, {20.0F, 16.0F, 20.0F}}));

    EXPECT_EQ(volume.findPath({-10.0F, 40.0F, 0.0F}, {10.0F, 3.0F, 0.0F}).status, NavVolume3D::Path::Status::Outside);
    EXPECT_FALSE(volume.findNearest({0.0F, 5.0F, 0.0F}, {.filter = nullptr, .searchExtents = {0.2F, 0.2F, 0.2F}, .maxNodes = 16, .smooth = true}).has_value());

    // Inside the wall the closest open point lies on either side of it, past the radius of the agent.
    const std::optional<NavVolume3D::Location> nearest = volume.findNearest({0.2F, 5.0F, 0.0F});
    ASSERT_TRUE(nearest.has_value());
    EXPECT_GE(std::fabs(nearest->position.x), 1.0F);
    EXPECT_NEAR(nearest->position.y, 5.0F, 1.0e-3F);
    EXPECT_EQ(volume.getAreas()[nearest->area - 1U], "open");
}

TEST_F(NavVolume3DTest, StopsRaysAtTheFaceOfClosedSpace) {
    const NavVolume3D volume = NavVolume3D::build(walledRoom(), settings({{-20.0F, 0.0F, -20.0F}, {20.0F, 16.0F, 20.0F}}));

    const std::optional<math::RayHit3D> blocked = volume.raycast({-10.0F, 3.0F, 0.0F}, {10.0F, 3.0F, 0.0F});
    ASSERT_TRUE(blocked.has_value());
    EXPECT_LE(blocked->point.x, -1.0F);
    EXPECT_GE(blocked->point.x, -1.51F);
    EXPECT_EQ(blocked->normal, (math::Vec3{-1.0F, 0.0F, 0.0F}));

    EXPECT_FALSE(volume.raycast({-10.0F, 13.0F, 0.0F}, {10.0F, 13.0F, 4.0F}).has_value());

    // A ray that starts inside the wall meets closed space at once.
    const std::optional<math::RayHit3D> inside = volume.raycast({0.0F, 3.0F, 0.0F}, {10.0F, 3.0F, 0.0F});
    ASSERT_TRUE(inside.has_value());
    EXPECT_EQ(inside->point, (math::Vec3{0.0F, 3.0F, 0.0F}));
    EXPECT_EQ(inside->fraction, 0.0F);

    // A ray that starts on the face of the wall meets the wall at once and leaves it freely.
    const std::optional<math::RayHit3D> touching = volume.raycast({-1.5F, 3.0F, 0.0F}, {10.0F, 3.0F, 0.0F});
    ASSERT_TRUE(touching.has_value());
    EXPECT_EQ(touching->fraction, 0.0F);
    EXPECT_EQ(touching->normal, blocked->normal);
    EXPECT_FALSE(volume.raycast({-1.5F, 3.0F, 0.0F}, {-10.0F, 3.0F, 0.0F}).has_value());
}

TEST_F(NavVolume3DTest, KeepsSwimmersInTheWaterAndBirdsAboveIt) {
    // A pool fills the room up to 4 meters, and a wall of 12 meters splits the room down to its floor.
    SourceGeometry3D source;
    addBox(source, {0.0F, -0.5F, 0.0F}, {20.0F, 0.5F, 20.0F});
    source.addVolume({.outline = {{-20.0F, 0.0F, -20.0F}, {-20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, 20.0F}, {20.0F, 0.0F, -20.0F}}, .bottom = 0.0F, .top = 4.0F, .area = "water"});
    addBox(source, {0.0F, 6.0F, 0.0F}, {0.5F, 6.0F, 20.0F});
    const NavVolume3D volume = NavVolume3D::build(source, settings({{-20.0F, 0.0F, -20.0F}, {20.0F, 16.0F, 20.0F}}));
    ASSERT_EQ(volume.getAreas(), (std::vector<std::string>{"open", "water"}));

    // The wall reaches the floor, so a fish finds no way across, while a bird flies over the wall.
    NavQueryFilter3D fish;
    fish.setExcluded(volume.getArea("open"), true);
    const NavVolume3D::QueryOptions swimming{.filter = &fish, .searchExtents = {2.0F, 2.0F, 2.0F}, .maxNodes = 65536, .smooth = true};
    const NavVolume3D::Path swim = volume.findPath({-10.0F, 2.0F, 0.0F}, {-10.0F, 2.0F, 15.0F}, swimming);
    ASSERT_EQ(swim.status, NavVolume3D::Path::Status::Complete);
    for (const math::Vec3 point : swim.points) {
        EXPECT_LE(point.y, 4.0F);
    }
    EXPECT_EQ(volume.findPath({-10.0F, 2.0F, 0.0F}, {10.0F, 2.0F, 0.0F}, swimming).status, NavVolume3D::Path::Status::Partial);

    NavQueryFilter3D bird;
    bird.setExcluded(volume.getArea("water"), true);
    const NavVolume3D::QueryOptions flying{.filter = &bird, .searchExtents = {2.0F, 2.0F, 2.0F}, .maxNodes = 65536, .smooth = true};
    const NavVolume3D::Path flight = volume.findPath({-10.0F, 8.0F, 0.0F}, {10.0F, 8.0F, 0.0F}, flying);
    ASSERT_EQ(flight.status, NavVolume3D::Path::Status::Complete);
    for (const math::Vec3 point : flight.points) {
        EXPECT_GE(point.y, 4.0F);
    }

    // A bird that starts over the water snaps to the air above it.
    const std::optional<NavVolume3D::Location> above = volume.findNearest({-10.0F, 3.0F, 0.0F}, flying);
    ASSERT_TRUE(above.has_value());
    EXPECT_GE(above->position.y, 4.0F);
}

TEST_F(NavVolume3DTest, GoesAroundSpaceThatAVolumeOfNoAreaCloses) {
    SourceGeometry3D source;
    addBox(source, {0.0F, -0.5F, 0.0F}, {20.0F, 0.5F, 20.0F});
    source.addVolume({.outline = {{-1.0F, 0.0F, -20.0F}, {-1.0F, 0.0F, 6.0F}, {1.0F, 0.0F, 6.0F}, {1.0F, 0.0F, -20.0F}}, .bottom = 0.0F, .top = 30.0F, .area = "none"});
    const NavVolume3D volume = NavVolume3D::build(source, settings({{-20.0F, 0.0F, -20.0F}, {20.0F, 12.0F, 20.0F}}));

    const NavVolume3D::Path path = volume.findPath({-10.0F, 5.0F, 0.0F}, {10.0F, 5.0F, 0.0F});
    ASSERT_EQ(path.status, NavVolume3D::Path::Status::Complete);
    float farthest = 0.0F;
    for (const math::Vec3 point : path.points) {
        farthest = std::max(farthest, point.z);
    }
    EXPECT_GE(farthest, 5.99F);
    EXPECT_TRUE(keepsToOpenSpace(volume, path));
}

TEST_F(NavVolume3DTest, BakesTheSameCellsOnTheJobSystem) {
    test::EngineFixture fixture;
    const SourceGeometry3D source = walledRoom();
    const NavVolume3D::Settings room = settings({{-20.0F, 0.0F, -20.0F}, {20.0F, 16.0F, 20.0F}});
    const NavVolume3D serial = NavVolume3D::build(source, room);
    const NavVolume3D parallel = NavVolume3D::build(source, room, &fixture.engine().getJobs());

    const std::vector<NavVolume3D::Cell> serialCells = serial.getCells();
    const std::vector<NavVolume3D::Cell> parallelCells = parallel.getCells();
    ASSERT_EQ(serialCells.size(), parallelCells.size());
    for (std::size_t cell = 0; cell < serialCells.size(); ++cell) {
        EXPECT_EQ(serialCells[cell].box, parallelCells[cell].box);
        EXPECT_EQ(serialCells[cell].area, parallelCells[cell].area);
    }

    std::optional<core::Result<NavVolume3D>> baked;
    NavVolume3D::buildAsync(fixture.engine().getJobs(), std::make_shared<const SourceGeometry3D>(source), room, [&baked](core::Result<NavVolume3D> value) { baked = std::move(value); });
    ASSERT_TRUE(fixture.frameUntil([&baked] { return baked.has_value(); }));
    ASSERT_TRUE(baked->isOk()) << baked->getFailure().message;
    EXPECT_EQ(baked->getValue().getCellCount(), serial.getCellCount());

    std::optional<core::Result<NavVolume3D::Path>> found;
    NavQueryFilter3D filter;
    serial.findPathAsync(fixture.engine().getJobs(), {-10.0F, 3.0F, 0.0F}, {10.0F, 3.0F, 0.0F}, {.filter = &filter, .searchExtents = {2.0F, 2.0F, 2.0F}, .maxNodes = 65536, .smooth = true}, [&found](core::Result<NavVolume3D::Path> value) { found = std::move(value); });
    ASSERT_TRUE(fixture.frameUntil([&found] { return found.has_value(); }));
    ASSERT_TRUE(found->isOk()) << found->getFailure().message;
    ASSERT_EQ(found->getValue().status, NavVolume3D::Path::Status::Complete);
    EXPECT_EQ(found->getValue().points, serial.findPath({-10.0F, 3.0F, 0.0F}, {10.0F, 3.0F, 0.0F}).points);
}

TEST_F(NavVolume3DTest, RepeatsASearchWithoutAllocating) {
    const NavVolume3D volume = NavVolume3D::build(walledRoom(), settings({{-20.0F, 0.0F, -20.0F}, {20.0F, 16.0F, 20.0F}}));
    VolumeSearch3D search;
    NavVolume3D::Path path;
    search.findPath(volume, {-10.0F, 3.0F, 0.0F}, {10.0F, 3.0F, 0.0F}, path);
    ASSERT_EQ(path.status, NavVolume3D::Path::Status::Complete);
    const std::vector<math::Vec3> first = path.points;

    const test::AllocationTracker tracker;
    search.findPath(volume, {-10.0F, 3.0F, 0.0F}, {10.0F, 3.0F, 0.0F}, path);
    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_EQ(path.points, first);
    EXPECT_GT(search.getExpandedCount(), 0U);
}

TEST_F(NavVolume3DTest, AnswersAPartialPathWhenTheSearchRunsOutOfNodes) {
    const NavVolume3D volume = NavVolume3D::build(walledRoom(), settings({{-20.0F, 0.0F, -20.0F}, {20.0F, 16.0F, 20.0F}}));

    const NavVolume3D::Path path = volume.findPath({-10.0F, 3.0F, 0.0F}, {10.0F, 3.0F, 0.0F}, {.filter = nullptr, .searchExtents = {2.0F, 2.0F, 2.0F}, .maxNodes = 4, .smooth = true});
    ASSERT_EQ(path.status, NavVolume3D::Path::Status::Partial);
    EXPECT_TRUE(keepsToOpenSpace(volume, path));
}

TEST_F(NavVolume3DTest, RefusesSettingsAndQueriesOutOfTheirRange) {
    const SourceGeometry3D source = walledRoom();
    NavVolume3D::Settings tiny = settings({{-20.0F, 0.0F, -20.0F}, {20.0F, 16.0F, 20.0F}});
    tiny.cellSize = 0.001F;
    EXPECT_EQ(errorOf([&] { static_cast<void>(NavVolume3D::build(source, tiny)); }), "The setting \"cellSize\" of a navigation volume must be a number from 0.01 to 100 meters.");

    NavVolume3D::Settings huge = settings({{-2000.0F, 0.0F, 0.0F}, {2000.0F, 1.0F, 1.0F}});
    huge.cellSize = 0.1F;
    EXPECT_EQ(errorOf([&] { static_cast<void>(NavVolume3D::build(source, huge)); }), "The bounds of a navigation volume hold more than 16384 voxels of its \"cellSize\" on a side. Give it larger cells or smaller bounds.");

    EXPECT_EQ(errorOf([] { static_cast<void>(NavVolume3D::build(SourceGeometry3D{}, NavVolume3D::Settings{})); }), "A navigation volume fills the bounds of its geometry, which holds no triangles, so give it the setting \"bounds\".");

    const NavVolume3D volume = NavVolume3D::build(source, settings({{-20.0F, 0.0F, -20.0F}, {20.0F, 16.0F, 20.0F}}));
    EXPECT_EQ(errorOf([&] { static_cast<void>(volume.findPath({}, {}, {.filter = nullptr, .searchExtents = {2.0F, 2.0F, 2.0F}, .maxNodes = 0, .smooth = true})); }), "The option \"maxNodes\" of a query of a navigation volume must be at least 1.");
    EXPECT_EQ(errorOf([&] { static_cast<void>(volume.getArea("lava")); }), "The navigation volume has no area \"lava\". Name it in a volume of the geometry that it bakes from.");
}

} // namespace haylen::navigation3d
