#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/debug/DebugDrawProvider.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Random.hpp"
#include "support/AllocationTracker.hpp"
#include "support/DamagedNavMeshes2D.hpp"
#include "support/EngineFixture.hpp"
#include "support/NavMeshBackends2D.hpp"

namespace haylen::navigation2d {

// Builds small worlds into navigation meshes of 2D and checks what they answer: the walkable area around holes and obstacles, paths that keep the radius of their agent from every wall across tiles, areas with costs, links across gaps, rays, random points, the bytes of a file and the drawing of a mesh.
class NavMesh2DTest : public ::testing::Test {
  protected:
    using Polygon = std::vector<math::Vec2>;

    // Counts the lines and rings that a debug drawing receives.
    class Recording final : public debug::DebugDrawProvider {
      public:
        std::size_t lines = 0;
        std::size_t shapes = 0;

        [[nodiscard]] debug::DrawingDestination getDestination() noexcept override {
            return debug::DrawingDestination::World;
        }
        [[nodiscard]] float getUnitSize() noexcept override {
            return 1.0F;
        }
        void drawLine(math::Vec3, math::Vec3, float, math::Color) noexcept override {
            ++lines;
        }
        void drawPolyline(std::span<const HaylenVec3>, float, math::Color) noexcept override {
            ++shapes;
        }
        void drawOutline(std::span<const HaylenVec3>, float, math::Color) noexcept override {
            ++shapes;
        }
        void drawCircle(math::Vec3, float, math::Color) noexcept override {
            ++shapes;
        }
        void drawRing(math::Vec3, float, float, math::Color) noexcept override {
            ++shapes;
        }
        void drawArc(math::Vec3, float, float, float, float, math::Color) noexcept override {}
        void drawText(math::Vec3, std::string_view, float, math::Color) noexcept override {}
        void setDepthTest(bool) noexcept override {}
    };

    static Polygon box(float x, float y, float width, float height) {
        return {{x, y}, {x + width, y}, {x + width, y + height}, {x, y + height}};
    }

    [[nodiscard]] static NavMeshSettings2D settings(float tileSize = 128.0F) {
        NavMeshSettings2D made;
        made.tileSize = tileSize;
        return made;
    }

    // A floor of the width and the height from the origin, with holes.
    [[nodiscard]] static SourceGeometry2D floor(float width, float height, std::span<const Polygon> holes = {}) {
        SourceGeometry2D source;
        source.addPolygon(box(0.0F, 0.0F, width, height));
        for (const Polygon& hole : holes) {
            source.addPolygon(hole, SourceGeometry2D::kNone);
        }

        return source;
    }

    // Adds regular polygons with random centers, sizes and turns inside an 800 by 600 floor as holes, and returns them.
    static std::vector<Polygon> addPolygons(SourceGeometry2D& source, math::Random& random, int count, int corners) {
        std::vector<Polygon> added;
        for (int obstacle = 0; obstacle < count; ++obstacle) {
            const math::Vec2 center{random.range(50.0F, 750.0F), random.range(50.0F, 550.0F)};
            const float size = random.range(15.0F, 60.0F);
            const float turn = random.range(0.0F, 3.14F);
            Polygon& polygon = added.emplace_back();
            for (int corner = 0; corner < corners; ++corner) {
                polygon.push_back(center + math::Vec2::fromAngle(turn + static_cast<float>(corner) * 2.0F * std::numbers::pi_v<float> / static_cast<float>(corners), size));
            }

            source.addPolygon(polygon, SourceGeometry2D::kNone);
        }

        return added;
    }

    // Checks that every triangle turns counterclockwise and returns the area they cover together.
    static float checkTriangles(const NavMesh2D& mesh) {
        const NavMesh2D::Triangles triangles = mesh.getTriangles();
        EXPECT_EQ(triangles.corners.size(), triangles.areas.size() * 3U);
        float area = 0.0F;
        for (std::size_t corner = 0; corner + 2 < triangles.corners.size(); corner += 3) {
            const math::Vec2 a = triangles.corners[corner];
            const float twice = math::Vec2::cross(triangles.corners[corner + 1] - a, triangles.corners[corner + 2] - a);
            EXPECT_GT(twice, 0.0F);
            area += twice * 0.5F;
        }

        return area;
    }

    [[nodiscard]] static bool contains(const NavMesh2D& mesh, math::Vec2 point) {
        const std::optional<NavMesh2D::Location> nearest = mesh.findNearest(point, {.searchExtents = {0.01F, 0.01F}});
        return nearest.has_value() && math::Vec2::distance(nearest->position, point) < 0.01F;
    }

    // Samples every leg of a path and checks that it never leaves the mesh.
    static void expectInside(const NavMesh2D& mesh, std::span<const math::Vec2> path) {
        for (std::size_t index = 1; index < path.size(); ++index) {
            for (int sample = 0; sample <= 20; ++sample) {
                const math::Vec2 point = math::Vec2::lerp(path[index - 1], path[index], static_cast<float>(sample) / 20.0F);
                EXPECT_TRUE(contains(mesh, point)) << point.x << "," << point.y;
            }
        }
    }

    // Checks that no leg of a path comes closer than the radius to any of the corners.
    static void expectClear(std::span<const math::Vec2> path, std::span<const math::Vec2> corners, float radius) {
        for (std::size_t index = 1; index < path.size(); ++index) {
            for (const math::Vec2 corner : corners) {
                EXPECT_GE(math::Geometry2D::distanceToSegment({path[index - 1], path[index]}, corner), radius - 1e-3F) << corner.x << "," << corner.y;
            }
        }
    }
};

TEST_F(NavMesh2DTest, CoversTheWalkableAreaAroundHolesInEveryTile) {
    const NavMesh2D open = NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), floor(400.0F, 300.0F), settings());
    EXPECT_EQ(open.getTileCount(), 12U);
    EXPECT_NEAR(checkTriangles(open), 400.0F * 300.0F, 1.0F);

    // Overlapping holes and holes that stick out of the floor merge into one blocked area.
    const std::array<Polygon, 4> holes{box(20.0F, 20.0F, 40.0F, 40.0F), box(150.0F, 100.0F, 100.0F, 100.0F), box(200.0F, 150.0F, 100.0F, 100.0F), box(350.0F, -50.0F, 100.0F, 100.0F)};
    const NavMesh2D mesh = NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), floor(400.0F, 300.0F, holes), settings());
    const float expected = 400.0F * 300.0F - 1600.0F - (10000.0F + 10000.0F - 2500.0F) - 50.0F * 50.0F;
    EXPECT_NEAR(checkTriangles(mesh), expected, 1.0F);
    EXPECT_FALSE(contains(mesh, {200.0F, 150.0F}));
    EXPECT_FALSE(contains(mesh, {275.0F, 175.0F}));
    EXPECT_FALSE(contains(mesh, {375.0F, 25.0F}));
    EXPECT_TRUE(contains(mesh, {100.0F, 150.0F}));
    EXPECT_FALSE(mesh.findNearest({600.0F, 150.0F}).has_value());
}

TEST_F(NavMesh2DTest, WalksStraightAcrossTheBordersOfTiles) {
    const NavMesh2D mesh = NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), floor(400.0F, 300.0F), settings(64.0F));
    const NavMesh2D::Path path = mesh.findPath({10.0F, 10.0F}, {390.0F, 290.0F}, {.radius = 8.0F});
    ASSERT_EQ(path.status, NavMesh2D::Path::Status::Complete);
    ASSERT_EQ(path.points.size(), 2U);
    EXPECT_NEAR(path.length, math::Vec2::distance({10.0F, 10.0F}, {390.0F, 290.0F}), 1e-2F);
}

TEST_F(NavMesh2DTest, PullsPathsTightAroundCornersWithTheAgentRadius) {
    const std::array<Polygon, 1> wall{box(190.0F, -10.0F, 20.0F, 250.0F)};
    const NavMesh2D mesh = NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), floor(400.0F, 300.0F, wall), settings());

    // A wall across the middle leaves a gap at the top, so the path turns at the wall end.
    const NavMesh2D::Path tight = mesh.findPath({20.0F, 150.0F}, {380.0F, 150.0F});
    ASSERT_EQ(tight.status, NavMesh2D::Path::Status::Complete);
    ASSERT_GE(tight.points.size(), 3U);
    EXPECT_EQ(tight.points.front(), (math::Vec2{20.0F, 150.0F}));
    EXPECT_EQ(tight.points.back(), (math::Vec2{380.0F, 150.0F}));
    expectInside(mesh, tight.points);
    EXPECT_NEAR(tight.points[1].y, 240.0F, 0.5F);
    EXPECT_GT(tight.length, 360.0F);

    // With a radius the corners move off the wall ends, and the path grows longer.
    const NavMesh2D::Path padded = mesh.findPath({20.0F, 150.0F}, {380.0F, 150.0F}, {.radius = 10.0F});
    ASSERT_EQ(padded.status, NavMesh2D::Path::Status::Complete);
    ASSERT_GE(padded.points.size(), 3U);
    expectInside(mesh, padded.points);
    expectClear(padded.points, std::vector<math::Vec2>{{190.0F, 240.0F}, {210.0F, 240.0F}}, 10.0F);
    EXPECT_GT(padded.length, tight.length);

    // A gap narrower than the agent closes the way, so the path ends as close to the goal as the agent gets.
    const NavMesh2D::Path blocked = mesh.findPath({20.0F, 150.0F}, {380.0F, 150.0F}, {.radius = 40.0F});
    EXPECT_EQ(blocked.status, NavMesh2D::Path::Status::Partial);
    ASSERT_FALSE(blocked.points.empty());
    EXPECT_LT(blocked.points.back().x, 190.0F);

    const NavMesh2D::Path outside = mesh.findPath({-100.0F, 150.0F}, {380.0F, 150.0F});
    EXPECT_EQ(outside.status, NavMesh2D::Path::Status::Outside);
    EXPECT_TRUE(outside.points.empty());
    EXPECT_THROW(static_cast<void>(mesh.findPath({20.0F, 150.0F}, {380.0F, 150.0F}, {.radius = -1.0F})), std::invalid_argument);

    const std::optional<NavMesh2D::Location> snapped = mesh.findNearest({200.0F, 100.0F});
    ASSERT_TRUE(snapped.has_value());
    EXPECT_NEAR(std::fabs(snapped->position.x - 200.0F), 10.0F, 0.01F);
}

TEST_F(NavMesh2DTest, KeepsEveryLegTheRadiusAwayFromTheCornersItTurnsAround) {
    // A right-angle bend around one corner.
    const std::array<Polygon, 1> block{box(60.0F, -20.0F, 260.0F, 260.0F)};
    const NavMesh2D bend = NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), floor(300.0F, 300.0F, block), settings());
    const NavMesh2D::Path around = bend.findPath({30.0F, 20.0F}, {280.0F, 270.0F}, {.radius = 10.0F});
    ASSERT_GE(around.points.size(), 3U);
    expectInside(bend, around.points);
    expectClear(around.points, std::vector<math::Vec2>{{60.0F, 240.0F}}, 10.0F);

    // A turn back around the end of a thin wall passes both of its corners.
    const std::array<Polygon, 1> thin{box(140.0F, -20.0F, 20.0F, 220.0F)};
    const NavMesh2D hairpin = NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), floor(300.0F, 300.0F, thin), settings());
    const NavMesh2D::Path back = hairpin.findPath({70.0F, 50.0F}, {230.0F, 50.0F}, {.radius = 10.0F});
    ASSERT_GE(back.points.size(), 4U);
    expectInside(hairpin, back.points);
    expectClear(back.points, std::vector<math::Vec2>{{140.0F, 200.0F}, {160.0F, 200.0F}}, 10.0F);
}

TEST_F(NavMesh2DTest, StepsIntoRoomFromPointsCloserThanTheRadiusToWalls) {
    const std::array<Polygon, 1> wall{box(140.0F, -20.0F, 20.0F, 150.0F)};
    const NavMesh2D mesh = NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), floor(300.0F, 200.0F, wall), settings());

    // The start hugs the left wall, and the goal lies on the right wall, where the nearest point of a click beyond it lands.
    const math::Vec2 start{3.0F, 50.0F};
    const std::optional<NavMesh2D::Location> goal = mesh.findNearest({320.0F, 50.0F}, {.searchExtents = {64.0F, 64.0F}});
    ASSERT_TRUE(goal.has_value());
    const NavMesh2D::Path path = mesh.findPath(start, goal->position, {.radius = 10.0F});
    ASSERT_GE(path.points.size(), 4U);
    EXPECT_EQ(path.points.front(), start);
    EXPECT_EQ(path.points.back(), goal->position);
    EXPECT_NEAR(path.points[1].x, 10.0F, 1e-3F);
    EXPECT_NEAR(path.points[1].y, 50.0F, 1e-3F);
    EXPECT_NEAR(path.points[path.points.size() - 2].x, 290.0F, 1e-3F);
    expectInside(mesh, path.points);
    expectClear(std::span(path.points).subspan(1, path.points.size() - 2), std::vector<math::Vec2>{{140.0F, 130.0F}, {160.0F, 130.0F}}, 10.0F);

    // A start in a corner steps to the point the radius away from both walls.
    const NavMesh2D::Path cornered = mesh.findPath({1.0F, 1.0F}, {100.0F, 100.0F}, {.radius = 10.0F});
    ASSERT_GE(cornered.points.size(), 3U);
    EXPECT_NEAR(cornered.points[1].x, 10.0F, 1e-3F);
    EXPECT_NEAR(cornered.points[1].y, 10.0F, 1e-3F);

    // A corridor narrower than the agent leaves no room anywhere in it.
    const NavMesh2D corridor = NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), floor(200.0F, 12.0F), settings());
    EXPECT_EQ(corridor.findPath({20.0F, 6.0F}, {180.0F, 6.0F}, {.radius = 10.0F}).status, NavMesh2D::Path::Status::Outside);
    EXPECT_EQ(corridor.findPath({20.0F, 6.0F}, {180.0F, 6.0F}, {.radius = 5.0F}).points.size(), 2U);
}

TEST_F(NavMesh2DTest, KeepsAnAgentOnItsSideOfAGapTooNarrowForIt) {
    // The four posts leave the agent two places in the middle tile, both in one triangle that it cannot leave, with a gap of 69 between two posts that its width of 78 does not fit through.
    const std::array<Polygon, 4> posts{box(82.2F, 82.2F, 0.2F, 0.2F), box(33.2F, 33.2F, 0.2F, 0.2F), box(100.1F, 15.3F, 0.2F, 0.2F), box(15.3F, 100.1F, 0.2F, 0.2F)};
    const NavMesh2D mesh = NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), floor(123.0F, 123.0F, posts), settings(41.0F));
    const NavMesh2D::Path path = mesh.findPath({71.94F, 43.66F}, {43.66F, 71.94F}, {.radius = 39.0F});
    EXPECT_EQ(path.status, NavMesh2D::Path::Status::Partial);
    EXPECT_LT(path.length, 5.0F);
}

TEST_F(NavMesh2DTest, KeepsRandomPathsInsideTheMesh) {
    int found = 0;
    for (const int seed : {4, 17, 45}) {
        SourceGeometry2D source = floor(800.0F, 600.0F);
        math::Random random(static_cast<std::uint64_t>(seed));
        addPolygons(source, random, 25, 3 + seed % 4);
        const NavMesh2D mesh = NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), source, settings());
        checkTriangles(mesh);

        for (int probe = 0; probe < 30; ++probe) {
            const std::optional<NavMesh2D::Location> start = mesh.findRandomPoint(random);
            const std::optional<NavMesh2D::Location> goal = mesh.findRandomPoint(random);
            ASSERT_TRUE(start.has_value());
            ASSERT_TRUE(goal.has_value());
            const float radius = random.range(0.0F, 12.0F);
            const NavMesh2D::Path path = mesh.findPath(start->position, goal->position, {.radius = radius});
            if (path.status != NavMesh2D::Path::Status::Complete) {
                continue;
            }

            expectInside(mesh, path.points);
            EXPECT_GE(path.length + 1e-3F, math::Vec2::distance(start->position, goal->position));
            ++found;
        }
    }

    EXPECT_GT(found, 40);
}

// Overlapping squares make many cocircular corners, where rounding could otherwise flip one diagonal back and forth forever, and crossing squares cut each other at computed points, which needs an exact orientation test.
TEST_F(NavMesh2DTest, BuildsAmongManyOverlappingAndCrossingSquares) {
    SourceGeometry2D yard;
    yard.addBox({2048.0F, 2048.0F}, {2048.0F, 2048.0F});
    math::Random random(12);
    for (int obstacle = 0; obstacle < 400; ++obstacle) {
        const math::Vec2 center{random.range(100.0F, 3996.0F), random.range(100.0F, 3996.0F)};
        const float size = random.range(10.0F, 60.0F);
        yard.addBox(center, {size, size}, {.area = SourceGeometry2D::kNone});
    }
    EXPECT_GT(checkTriangles(NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), yard, NavMeshSettings2D{})), 0.0F);

    for (const auto& [seed, count] : std::array<std::pair<int, int>, 3>{{{77, 25}, {220, 25}, {97, 80}}}) {
        SourceGeometry2D source = floor(800.0F, 600.0F);
        math::Random crossing(static_cast<std::uint64_t>(seed));
        addPolygons(source, crossing, count, 4);
        EXPECT_GT(checkTriangles(NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), source, settings())), 0.0F);
    }
}

TEST_F(NavMesh2DTest, WeighsAreasByTheCostsOfTheFilterAndSkipsExcludedOnes) {
    SourceGeometry2D source = floor(300.0F, 100.0F);
    source.addPolygon(box(100.0F, 0.0F, 100.0F, 80.0F), "water");
    const NavMesh2D mesh = NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), source, settings());
    ASSERT_EQ(mesh.getAreas(), (std::vector<std::string>{"ground", "water"}));
    EXPECT_EQ(mesh.getArea("water"), 2U);
    EXPECT_THROW(static_cast<void>(mesh.getArea("lava")), std::invalid_argument);

    const std::optional<NavMesh2D::Location> wet = mesh.findNearest({150.0F, 20.0F});
    ASSERT_TRUE(wet.has_value());
    EXPECT_EQ(wet->area, 2U);

    const NavMesh2D::Path straight = mesh.findPath({50.0F, 20.0F}, {250.0F, 20.0F});
    ASSERT_EQ(straight.points.size(), 2U);

    NavQueryFilter2D slowWater;
    slowWater.setCost(mesh.getArea("water"), 10.0F);
    const NavMesh2D::Path dry = mesh.findPath({50.0F, 20.0F}, {250.0F, 20.0F}, {.filter = &slowWater});
    ASSERT_EQ(dry.status, NavMesh2D::Path::Status::Complete);
    EXPECT_GT(dry.points.size(), 2U);
    EXPECT_GT(dry.length, straight.length);

    NavQueryFilter2D noWater;
    noWater.setExcluded(mesh.getArea("water"), true);
    EXPECT_FALSE(mesh.findNearest({150.0F, 20.0F}, {.filter = &noWater, .searchExtents = {1.0F, 1.0F}}).has_value());
    EXPECT_EQ(mesh.findPath({50.0F, 20.0F}, {250.0F, 20.0F}, {.filter = &noWater}).status, NavMesh2D::Path::Status::Complete);
}

TEST_F(NavMesh2DTest, CastsRaysAlongTheMeshToTheWalls) {
    const std::array<Polygon, 1> wall{box(140.0F, -20.0F, 20.0F, 150.0F)};
    const NavMesh2D mesh = NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), floor(300.0F, 200.0F, wall), settings());

    const std::optional<NavRayHit2D> hit = mesh.raycast({20.0F, 50.0F}, {280.0F, 50.0F});
    ASSERT_TRUE(hit.has_value());
    EXPECT_NEAR(hit->hit.point.x, 140.0F, 1e-3F);
    EXPECT_NEAR(hit->hit.normal.x, -1.0F, 1e-3F);
    EXPECT_NEAR(hit->hit.distance, 120.0F, 1e-2F);
    EXPECT_NEAR(hit->hit.fraction, 120.0F / 260.0F, 1e-4F);
    EXPECT_NE(hit->polygon, 0U);

    EXPECT_FALSE(mesh.raycast({20.0F, 180.0F}, {280.0F, 180.0F}).has_value());

    const std::optional<NavRayHit2D> outside = mesh.raycast({-200.0F, 50.0F}, {20.0F, 50.0F});
    ASSERT_TRUE(outside.has_value());
    EXPECT_EQ(outside->hit.point, (math::Vec2{-200.0F, 50.0F}));
    EXPECT_EQ(outside->polygon, 0U);
}

TEST_F(NavMesh2DTest, FindsTheClosestWallWithinTheRadiusFromEveryPlace) {
    constexpr float kSide = 1000.0F;
    const NavMesh2D mesh = NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), floor(kSide, kSide), settings(32.0F));
    for (float x = 50.0F; x < kSide; x += 90.0F) {
        for (float y = 45.0F; y < kSide; y += 90.0F) {
            const float distance = std::min({x, y, kSide - x, kSide - y});
            const std::optional<NavMesh2D::WallHit> wall = mesh.findDistanceToWall({x, y}, distance * 1.1F);
            ASSERT_TRUE(wall.has_value()) << x << ", " << y;
            EXPECT_NEAR(wall->distance, distance, 1e-2F) << x << ", " << y;
            EXPECT_FALSE(mesh.findDistanceToWall({x, y}, distance * 0.9F).has_value()) << x << ", " << y;
        }
    }
}

// A move walks the triangles along its way and slides along the wall it meets, so it never rounds the end of a wall that lies past the wall it hit.
TEST_F(NavMesh2DTest, SlidesAlongTheWallsItMeetsWithoutRoundingTheirEnds) {
    const std::array<Polygon, 1> wall{box(140.0F, -20.0F, 20.0F, 150.0F)};
    const NavMesh2D mesh = NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), floor(300.0F, 200.0F, wall), settings());

    const std::optional<NavMesh2D::Location> slid = mesh.moveAlongSurface({130.0F, 50.0F}, {170.0F, 70.0F});
    ASSERT_TRUE(slid.has_value());
    EXPECT_NEAR(slid->position.x, 140.0F, 1e-2F);
    EXPECT_NEAR(slid->position.y, 70.0F, 1e-2F);

    const std::optional<NavMesh2D::Location> nearEnd = mesh.moveAlongSurface({135.0F, 125.0F}, {165.0F, 128.0F});
    ASSERT_TRUE(nearEnd.has_value());
    EXPECT_NEAR(nearEnd->position.x, 140.0F, 1e-2F);
    EXPECT_NEAR(nearEnd->position.y, 128.0F, 1e-2F);

    const std::optional<NavMesh2D::Location> open = mesh.moveAlongSurface({20.0F, 180.0F}, {60.0F, 170.0F});
    ASSERT_TRUE(open.has_value());
    EXPECT_EQ(open->position, (math::Vec2{60.0F, 170.0F}));
    EXPECT_FALSE(mesh.moveAlongSurface({-200.0F, 50.0F}, {20.0F, 50.0F}).has_value());
}

TEST_F(NavMesh2DTest, FindsTheSameRandomPointsForTheSameSeed) {
    const NavMesh2D mesh = NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), floor(300.0F, 300.0F), settings());
    math::Random first(7);
    math::Random second(7);
    for (int pick = 0; pick < 20; ++pick) {
        const std::optional<NavMesh2D::Location> a = mesh.findRandomPoint(first);
        const std::optional<NavMesh2D::Location> b = mesh.findRandomPoint(second);
        ASSERT_TRUE(a.has_value());
        ASSERT_TRUE(b.has_value());
        EXPECT_EQ(a->position, b->position);
        EXPECT_TRUE(contains(mesh, a->position));
    }

    const std::optional<NavMesh2D::Location> near = mesh.findRandomPointAround({150.0F, 150.0F}, 20.0F, first);
    ASSERT_TRUE(near.has_value());
    EXPECT_LE(math::Vec2::distance(near->position, {150.0F, 150.0F}), 20.0F + 1e-3F);
}

TEST_F(NavMesh2DTest, CrossesAGapByALinkThatGoesOneWayAndAddsLinksAtRunTime) {
    SourceGeometry2D source;
    source.addPolygon(box(0.0F, 0.0F, 100.0F, 100.0F));
    source.addPolygon(box(200.0F, 0.0F, 100.0F, 100.0F));
    source.addLink({.from = {95.0F, 50.0F}, .to = {205.0F, 50.0F}, .bidirectional = false, .kind = NavLink2D::Kind::Jump});
    NavMesh2D mesh = NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), source, settings());
    ASSERT_EQ(mesh.getLinkCount(), 1U);

    const NavMesh2D::Path forward = mesh.findPath({50.0F, 50.0F}, {250.0F, 50.0F});
    ASSERT_EQ(forward.status, NavMesh2D::Path::Status::Complete);
    ASSERT_EQ(forward.links.size(), forward.points.size());
    EXPECT_NE(std::ranges::find(forward.links, 1U), forward.links.end());
    EXPECT_EQ(mesh.findPath({250.0F, 50.0F}, {50.0F, 50.0F}).status, NavMesh2D::Path::Status::Partial);

    // A link back joins the mesh in the next update, which rebuilds no tile.
    const std::uint32_t back = mesh.addLink({.from = {205.0F, 80.0F}, .to = {95.0F, 80.0F}, .bidirectional = false});
    EXPECT_FALSE(mesh.isUpToDate());
    EXPECT_EQ(mesh.getPendingTileCount(), 0U);
    mesh.update(nullptr);
    EXPECT_TRUE(mesh.isUpToDate());
    EXPECT_EQ(mesh.findPath({250.0F, 50.0F}, {50.0F, 50.0F}).status, NavMesh2D::Path::Status::Complete);
    ASSERT_TRUE(mesh.getLink(back).has_value());

    EXPECT_TRUE(mesh.removeLink(back));
    EXPECT_FALSE(mesh.removeLink(back));
    mesh.update(nullptr);
    EXPECT_EQ(mesh.findPath({250.0F, 50.0F}, {50.0F, 50.0F}).status, NavMesh2D::Path::Status::Partial);
}

TEST_F(NavMesh2DTest, CarvesTheMeshAroundAnObstacleAndRebuildsOnlyTheTilesItTouches) {
    NavMesh2D mesh = NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), floor(512.0F, 512.0F), settings());
    ASSERT_EQ(mesh.getTileCount(), 16U);
    const float full = checkTriangles(mesh);

    // A crate inside one tile rebuilds that tile alone, and the path goes around it once the tile is in place.
    const std::uint32_t crate = mesh.addObstacle(NavObstacle2D::box({64.0F, 64.0F}, {20.0F, 20.0F}));
    EXPECT_EQ(mesh.getPendingTileCount(), 1U);
    EXPECT_EQ(mesh.findPath({10.0F, 64.0F}, {118.0F, 64.0F}).points.size(), 2U);
    mesh.update(nullptr);
    EXPECT_TRUE(mesh.isUpToDate());
    EXPECT_NEAR(checkTriangles(mesh), full - 40.0F * 40.0F, 1.0F);
    EXPECT_GT(mesh.findPath({10.0F, 64.0F}, {118.0F, 64.0F}).points.size(), 2U);

    // A circle on the corner of four tiles rebuilds the four of them, and the crate that moves rebuilds the tile it leaves and the two that it turns into.
    static_cast<void>(mesh.addObstacle(NavObstacle2D::circle({256.0F, 256.0F}, 10.0F)));
    mesh.setObstacle(crate, NavObstacle2D::box({400.0F, 64.0F}, {20.0F, 20.0F}, 0.5F));
    EXPECT_EQ(mesh.getPendingTileCount(), 7U);
    mesh.update(nullptr);
    EXPECT_EQ(mesh.findPath({10.0F, 64.0F}, {118.0F, 64.0F}).points.size(), 2U);
    EXPECT_FALSE(contains(mesh, {256.0F, 256.0F}));

    EXPECT_TRUE(mesh.removeObstacle(crate));
    EXPECT_FALSE(mesh.removeObstacle(crate));
    EXPECT_EQ(mesh.getObstacleCount(), 1U);
    EXPECT_THROW(static_cast<void>(mesh.addObstacle(NavObstacle2D::circle({0.0F, 0.0F}, 0.0F))), std::invalid_argument);
}

TEST_F(NavMesh2DTest, BuildsTheSameMeshInJobsAsOnOneThread) {
    test::EngineFixture fixture;
    SourceGeometry2D source = floor(800.0F, 600.0F);
    math::Random random(3);
    addPolygons(source, random, 20, 5);
    const NavMesh2D serial = NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), source, settings());

    std::optional<core::Result<NavMesh2D>> built;
    NavMesh2D::buildAsync(fixture.engine().getJobs(), test::NavMeshBackends2D::getDelaunay(), std::make_shared<const SourceGeometry2D>(source), settings(), [&built](core::Result<NavMesh2D> value) { built = std::move(value); });
    ASSERT_TRUE(fixture.frameUntil([&built] { return built.has_value(); }));
    ASSERT_TRUE(built->isOk()) << built->getFailure().message;
    EXPECT_EQ(built->getValue().getTriangles().corners, serial.getTriangles().corners);
}

// Work whose owner ended answers nobody, while the owners that live still hear theirs.
TEST_F(NavMesh2DTest, AnswersOnlyTheOwnersThatLive) {
    test::EngineFixture fixture;
    core::LifetimeSource gone;
    const core::LifetimeSource alive;
    std::vector<std::string> answers;
    std::optional<core::Result<NavMesh2D>> built;
    const auto source = std::make_shared<const SourceGeometry2D>(floor(300.0F, 200.0F));

    // clang-format off
    NavMesh2D::buildAsync(fixture.engine().getJobs(), test::NavMeshBackends2D::getDelaunay(), source, settings(), [&answers](core::Result<NavMesh2D>) {
        answers.emplace_back("the build of the ended owner");
    }, gone.getLifetime());
    // clang-format on
    gone.end();
    NavMesh2D::buildAsync(fixture.engine().getJobs(), test::NavMeshBackends2D::getDelaunay(), source, settings(), [&built](core::Result<NavMesh2D> value) { built = std::move(value); }, alive.getLifetime());
    ASSERT_TRUE(fixture.frameUntil([&built] { return built.has_value(); }));
    ASSERT_TRUE(built->isOk()) << built->getFailure().message;

    NavMesh2D mesh = std::move(*built).getValue();
    static_cast<void>(mesh.addObstacle(NavObstacle2D::circle({150.0F, 100.0F}, 10.0F)));
    mesh.whenUpToDate([&answers](const core::Result<void>&) { answers.emplace_back("the update of the ended owner"); }, gone.getLifetime());
    mesh.whenUpToDate([&answers](const core::Result<void>& result) { answers.emplace_back(result.isOk() ? "up to date" : "a failure"); }, alive.getLifetime());
    mesh.update(&fixture.engine().getJobs());
    ASSERT_TRUE(fixture.frameUntil([&mesh] { return mesh.isUpToDate(); }));
    EXPECT_EQ(answers, std::vector<std::string>{"up to date"});
}

TEST_F(NavMesh2DTest, WritesAndReadsBackTheSameMesh) {
    SourceGeometry2D source = floor(300.0F, 200.0F);
    source.addPolygon(box(100.0F, 0.0F, 100.0F, 80.0F), "water");
    source.addLink({.from = {20.0F, 20.0F}, .to = {280.0F, 180.0F}, .kind = NavLink2D::Kind::Teleport});
    NavMesh2D mesh = NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), source, settings(64.0F));
    static_cast<void>(mesh.addObstacle(NavObstacle2D::circle({50.0F, 150.0F}, 10.0F)));
    mesh.update(nullptr);

    const std::vector<std::uint8_t> bytes = mesh.encode();
    const NavMesh2D read = NavMesh2D::decode(test::NavMeshBackends2D::getDelaunay(), bytes, "room.navmesh2d");
    EXPECT_EQ(read.getAreas(), mesh.getAreas());
    EXPECT_EQ(read.getSettings(), mesh.getSettings());
    EXPECT_EQ(read.getLink(1), mesh.getLink(1));
    EXPECT_EQ(read.getObstacleCount(), 0U);
    EXPECT_EQ(read.encode(), bytes);

    // The file holds the triangles of every tile without the obstacle, which the mesh that reads takes as they are.
    EXPECT_EQ(read.getTriangles().corners, NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), source, settings(64.0F)).getTriangles().corners);
    EXPECT_EQ(read.findPath({10.0F, 100.0F}, {290.0F, 100.0F}).points, NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), source, settings(64.0F)).findPath({10.0F, 100.0F}, {290.0F, 100.0F}).points);
}

// A float far from the origin lands farther from the border of a tile that cuts a wall than one near it.
TEST_F(NavMesh2DTest, ReadsBackAMeshFarFromTheOrigin) {
    SourceGeometry2D source;
    source.addBox({200000.0F, 200000.0F}, {100.0F, 100.0F}, {.rotation = 0.3F});
    const std::vector<std::uint8_t> bytes = NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), source, settings(64.0F)).encode();
    EXPECT_EQ(NavMesh2D::decode(test::NavMeshBackends2D::getDelaunay(), bytes, "far.navmesh2d").encode(), bytes);
}

TEST_F(NavMesh2DTest, RefusesEveryCutOfAFileWithTheSentenceOfADamagedFile) {
    const std::vector<std::uint8_t>& room = test::DamagedNavMeshes2D::getRoom();
    for (std::size_t size = 0; size < room.size(); ++size) {
        try {
            static_cast<void>(NavMesh2D::decode(test::NavMeshBackends2D::getDelaunay(), std::span(room).first(size), "room.navmesh2d"));
            ADD_FAILURE() << "A cut at " << size << " bytes read.";
        } catch (const content::Error& error) {
            EXPECT_NE(std::string(error.what()).find("room.navmesh2d"), std::string::npos);
        }
    }
}

// The last triangle of a file ends it with its three corners, its three neighbors and its area, so a neighbor that does not name it back or the area that cuts holes makes the file damaged.
TEST_F(NavMesh2DTest, RefusesTrianglesWhoseNeighborsOrAreasBreakTheirTile) {
    const std::vector<std::uint8_t>& room = test::DamagedNavMeshes2D::getRoom();
    ASSERT_GT(room.size(), 25U);

    const std::size_t neighbor = room.size() - 13;
    std::uint32_t value = 0;
    for (std::size_t index = 0; index < 4; ++index) {
        value |= static_cast<std::uint32_t>(room[neighbor + index]) << (8U * index);
    }

    std::vector<std::uint8_t> unshared = room;
    const std::uint32_t replaced = value == 0xFFFFFFFFU ? 0U : 0xFFFFFFFFU;
    for (std::size_t index = 0; index < 4; ++index) {
        unshared[neighbor + index] = static_cast<std::uint8_t>(replaced >> (8U * index));
    }
    EXPECT_THROW(static_cast<void>(NavMesh2D::decode(test::NavMeshBackends2D::getDelaunay(), unshared, "room.navmesh2d")), content::Error);

    std::vector<std::uint8_t> hole = room;
    hole.back() = 0;
    EXPECT_THROW(static_cast<void>(NavMesh2D::decode(test::NavMeshBackends2D::getDelaunay(), hole, "room.navmesh2d")), content::Error);
}

// Corners moved across the sides around them turn a triangle of the tile over, so the mesh covers ground twice and a path meets walls on both sides that leave no room between them.
TEST_F(NavMesh2DTest, RefusesATriangleThatIsTurnedOver) {
    const std::vector<std::uint8_t> moved{0x00, 0x3A, 0x01, 0x4D, 0x7D, 0x30, 0x3B, 0x3B, 0x4D, 0x01, 0x5D, 0xFB, 0xFB, 0xFF, 0xFB, 0xFB, 0x7D, 0xFB, 0xFB, 0xFB, 0xFB, 0xFB, 0xFB, 0xFB, 0xFB, 0xFB, 0x7D};
    EXPECT_THROW(static_cast<void>(NavMesh2D::decode(test::NavMeshBackends2D::getDelaunay(), test::DamagedNavMeshes2D::damage(moved), "room.navmesh2d")), content::Error);
}

TEST_F(NavMesh2DTest, ReadsFlippedBytesOnlyIntoMeshesThatStillAnswerQueries) {
    math::Random random(5);
    for (int input = 0; input < 400; ++input) {
        std::vector<std::uint8_t> bytes{0, static_cast<std::uint8_t>(random.range(0, 255)), static_cast<std::uint8_t>(random.range(0, 255))};
        for (int flip = 0; flip < 1 + input % 4; ++flip) {
            bytes.push_back(static_cast<std::uint8_t>(1U << static_cast<unsigned>(random.range(0, 7))));
        }
        test::DamagedNavMeshes2D::read(test::DamagedNavMeshes2D::damage(bytes));
    }
}

TEST_F(NavMesh2DTest, RefusesSettingsAndGeometryOutOfTheirRange) {
    EXPECT_THROW(static_cast<void>(NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), SourceGeometry2D{}, NavMeshSettings2D{})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), floor(100.0F, 100.0F), settings(0.0F))), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), floor(100000.0F, 100000.0F), settings(1.0F))), std::invalid_argument);

    SourceGeometry2D source;
    EXPECT_THROW(source.addPolygon(Polygon{{0.0F, 0.0F}, {1.0F, 0.0F}}), std::invalid_argument);
    EXPECT_THROW(source.addPolygon(Polygon{{0.0F, 0.0F}, {std::nanf(""), 0.0F}, {1.0F, 1.0F}}), std::invalid_argument);
    EXPECT_THROW(source.addLink({.from = {0.0F, 0.0F}, .to = {1.0F, 0.0F}, .radius = 0.0F}), std::invalid_argument);
}

// The edges of the triangles draw as lines, an obstacle adds its outline and a link its arrow, and a drawing of the same mesh allocates nothing.
TEST_F(NavMesh2DTest, DrawsTheEdgesLinksAndObstaclesOfAMeshWithoutAllocating) {
    NavMesh2D mesh = NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), floor(300.0F, 200.0F), settings());
    Recording plain;
    mesh.debugDraw(plain.getClient());
    ASSERT_GT(plain.lines, 0U);

    static_cast<void>(mesh.addObstacle(NavObstacle2D::circle({250.0F, 150.0F}, 10.0F)));
    static_cast<void>(mesh.addLink({.from = {20.0F, 20.0F}, .to = {60.0F, 20.0F}}));
    mesh.update(nullptr);
    Recording carved;
    mesh.debugDraw(carved.getClient());
    EXPECT_GT(carved.shapes, plain.shapes);

    Recording again;
    const test::AllocationTracker tracker;
    mesh.debugDraw(again.getClient());
    EXPECT_EQ(tracker.getTotal(), 0U);
}

} // namespace haylen::navigation2d
