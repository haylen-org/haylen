#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/particles/Cloth3D.hpp"
#include "haylen/3d/particles/EmitterConfig3D.hpp"
#include "haylen/3d/particles/Particles3DPlugin.hpp"
#include "haylen/3d/procedural/DistanceField3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::particles3d {

// The cloths that the CPU moves, as their meshes show them.
class Cloth3DTest : public ::testing::Test {
  protected:
    static constexpr int kSegments = 16;

    [[nodiscard]] static graphics3d::MeshData3D makeSheet() {
        return graphics3d::Primitives3D::plane({.widthSegments = kSegments, .depthSegments = kSegments});
    }

    [[nodiscard]] std::shared_ptr<Cloth3D> makeCloth(Cloth3D::Options options) {
        options.simulation = EmitterConfig3D::Simulation::Cpu;
        return app.engine().getService<Particles3DPlugin>().makeCloth(sheet, options);
    }

    static void run(Cloth3D& cloth, int updates) {
        for (int update = 0; update < updates; ++update) {
            cloth.update(Cloth3D::kStep);
        }
    }

    [[nodiscard]] static std::vector<math::Vec3> readPlaces(const Cloth3D& cloth) {
        const graphics3d::Mesh3D& mesh = cloth.getMesh();
        const auto stride = static_cast<std::size_t>(mesh.getStrides().front());
        std::vector<math::Vec3> places(mesh.getVertexCount());
        for (std::size_t vertex = 0; vertex < places.size(); ++vertex) {
            std::memcpy(&places[vertex], mesh.getVertexBytes(0).subspan(vertex * stride).data(), sizeof(math::Vec3));
        }

        return places;
    }

    // The area in square meters that the triangles between the places cover on a floor of six meters a side around the zero of the world, by the cells whose middle one of them covers.
    [[nodiscard]] static float measureFloor(std::span<const math::Vec3> places, std::span<const std::uint32_t> indices) {
        constexpr int kCells = 192;
        constexpr float kCell = 6.0F / static_cast<float>(kCells);
        constexpr float kHalf = 3.0F;
        std::vector<bool> covered(static_cast<std::size_t>(kCells) * static_cast<std::size_t>(kCells));
        const auto toFloor = [](const math::Vec3& place) { return math::Vec2{place.x + kHalf, place.z + kHalf} / kCell; };
        for (std::size_t index = 0; index + 2 < indices.size(); index += 3) {
            const std::array<math::Vec2, 3> corners{toFloor(places[indices[index]]), toFloor(places[indices[index + 1]]), toFloor(places[indices[index + 2]])};
            const auto [left, right] = std::minmax({corners[0].x, corners[1].x, corners[2].x});
            const auto [front, back] = std::minmax({corners[0].y, corners[1].y, corners[2].y});
            const float area = math::Vec2::cross(corners[1] - corners[0], corners[2] - corners[0]);
            for (int row = std::max(static_cast<int>(front), 0); row <= std::min(static_cast<int>(back), kCells - 1); ++row) {
                for (int column = std::max(static_cast<int>(left), 0); column <= std::min(static_cast<int>(right), kCells - 1); ++column) {
                    const math::Vec2 middle{static_cast<float>(column) + 0.5F, static_cast<float>(row) + 0.5F};
                    const float first = math::Vec2::cross(corners[1] - corners[0], middle - corners[0]) * area;
                    const float second = math::Vec2::cross(corners[2] - corners[1], middle - corners[1]) * area;
                    const float third = math::Vec2::cross(corners[0] - corners[2], middle - corners[2]) * area;
                    if (area != 0.0F && first >= 0.0F && second >= 0.0F && third >= 0.0F) {
                        covered[static_cast<std::size_t>(row * kCells + column)] = true;
                    }
                }
            }
        }

        return static_cast<float>(std::ranges::count(covered, true)) * kCell * kCell;
    }

    test::EngineFixture app;
    graphics3d::MeshData3D sheet = makeSheet();
};

// A sheet that hangs from one of its sides keeps its length and its pins, also while they move, and its bounds hold it.
TEST_F(Cloth3DTest, HangsWithinItsLengthFromThePinsThatItsPoseMoves) {
    const math::Quat upright = math::Quat::fromAxisAngle(math::Vec3::right(), math::Math::kHalfPi);
    const std::shared_ptr<Cloth3D> cloth = makeCloth({.pinnedBox = math::Box3D{{-1.0F, -0.01F, -0.51F}, {1.0F, 0.01F, -0.49F}}, .rotation = upright, .wind = {0.0F, 0.0F, 4.0F}});
    for (int update = 0; update < 180; ++update) {
        const math::Vec3 position{math::Math::sin(static_cast<float>(update) * 0.05F), 0.0F, 0.0F};
        cloth->setPose(position, upright);

        // The odd updates are too short for a step.
        cloth->update(Cloth3D::kStep * 0.5F);
        const std::vector<math::Vec3> places = readPlaces(*cloth);
        for (std::size_t vertex = 0; vertex < places.size(); ++vertex) {
            const math::Vec3 rest = position + upright.rotate(sheet.positions[vertex]);
            const math::Vec3 pin{rest.x, 0.5F, 0.0F};
            ASSERT_TRUE(places[vertex].isFinite());
            ASSERT_TRUE(cloth->getMesh().getBox().contains(places[vertex]));
            ASSERT_LT(math::Vec3::distance(places[vertex], pin), sheet.positions[vertex].z + 0.5F + (sheet.positions[vertex].z < -0.49F ? 1.0e-4F : 0.15F));
        }
    }
}

// A sheet without pins falls onto a ball, a solid of distances and the floor of its box, stays out of each of them and comes to rest.
TEST_F(Cloth3DTest, ComesToRestOnWhatItFallsOn) {
    constexpr float kRadius = 0.2F;
    constexpr math::Vec3 kBall{-0.25F, 0.0F, 0.0F};
    constexpr math::Vec3 kSolid{0.3F, 0.0F, 0.0F};
    const auto solid = std::make_shared<procedural3d::DistanceField3D>(procedural3d::DistanceField3D::Options{.spacing = 0.02F, .origin = {-0.3F, -0.3F, -0.3F}, .band = kRadius});
    solid->apply({.shape = {.radius = kRadius}});
    const std::shared_ptr<Cloth3D> cloth = makeCloth({.position = {0.0F, 0.5F, 0.0F}, .box = math::Box3D{{-2.0F, -0.1F, -2.0F}, {2.0F, 2.0F, 2.0F}}});
    cloth->setObstacles(std::array{Cloth3D::Obstacle{.position = kBall, .radius = kRadius}});
    cloth->setCollisionField({.field = solid, .position = kSolid});
    run(*cloth, 360);

    const std::vector<math::Vec3> before = readPlaces(*cloth);
    run(*cloth, 30);
    const std::vector<math::Vec3> places = readPlaces(*cloth);
    float highest = -1.0F;
    for (std::size_t vertex = 0; vertex < places.size(); ++vertex) {
        ASSERT_GT(math::Vec3::distance(places[vertex], kBall), kRadius);
        ASSERT_GT(math::Vec3::distance(places[vertex], kSolid), kRadius);
        ASSERT_GE(places[vertex].y, -0.1F);
        ASSERT_LT(math::Vec3::distance(places[vertex], before[vertex]), 0.02F);
        highest = std::max(highest, places[vertex].y);
    }

    EXPECT_NEAR(highest, kRadius, 0.05F);
}

// A curtain that lets go of its pins falls to the floor, and `restart` hangs it up again as it was made.
TEST_F(Cloth3DTest, FallsOnceItsPinsLetGoAndStartsAgain) {
    const std::shared_ptr<Cloth3D> cloth = makeCloth({.pinnedBox = math::Box3D{{-1.0F, -0.01F, -0.51F}, {1.0F, 0.01F, -0.49F}}, .rotation = math::Quat::fromAxisAngle(math::Vec3::right(), math::Math::kHalfPi), .box = math::Box3D{{-2.0F, -1.0F, -2.0F}, {2.0F, 2.0F, 2.0F}}});
    const std::vector<math::Vec3> made = readPlaces(*cloth);
    cloth->release();
    run(*cloth, 120);
    for (const math::Vec3& place : readPlaces(*cloth)) {
        ASSERT_LT(place.y, -0.4F);
    }

    cloth->restart();
    cloth->update(0.0F);
    const std::vector<math::Vec3> places = readPlaces(*cloth);
    for (std::size_t vertex = 0; vertex < places.size(); ++vertex) {
        ASSERT_LT(math::Vec3::distance(places[vertex], made[vertex]), 1.0e-5F);
    }
}

// A flag that lets go of its pole in a light wind falls into a heap whose layers stay apart, so it covers far more of the floor than one that passes through itself.
TEST_F(Cloth3DTest, FallsIntoAHeapWhoseLayersStayApart) {
    sheet = graphics3d::Primitives3D::plane({.size = {1.35F, 0.9F}, .widthSegments = 30, .depthSegments = 20});
    std::array<float, 2> covered{};
    for (const bool apart : {false, true}) {
        const std::shared_ptr<Cloth3D> cloth = makeCloth({
            .pinnedBox = math::Box3D{{-0.68F, -0.01F, -0.46F}, {-0.67F, 0.01F, 0.46F}},
            .position = {-1.39F, 1.78F, 0.0F},
            .rotation = math::Quat::fromAxisAngle(math::Vec3::right(), math::Math::kHalfPi),
            .selfCollision = apart,
            .wind = math::Vec3{1.0F, 0.0F, 0.2F}.getNormalized(),
            .box = math::Box3D{{-3.0F, 0.0F, -2.0F}, {3.0F, 3.0F, 2.0F}},
        });
        run(*cloth, 180);
        cloth->release();
        run(*cloth, 180);
        covered[apart ? 1 : 0] = measureFloor(readPlaces(*cloth), sheet.indices);
    }

    EXPECT_GT(covered[0], 0.03F);
    EXPECT_LT(covered[0], 0.2F);
    EXPECT_GT(covered[1], 0.35F);
}

} // namespace haylen::particles3d
