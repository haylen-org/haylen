#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/procedural/Metaballs3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "support/MeshChecks3D.hpp"

namespace haylen::procedural3d {

// Melts balls in a box of 4 meters with cells of 5 centimeters.
class Metaballs3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] graphics3d::MeshData3D build(const std::vector<Metaballs3D::Ball>& balls) {
        Geometry3D geometry;
        metaballs.build(balls, jobs, geometry);
        return graphics3d::MeshData3D::fromGeometry(std::move(geometry));
    }

    core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    Metaballs3D metaballs{{.spacing = 0.05F}};
};

TEST_F(Metaballs3DTest, ABallAloneIsASphereOfItsRadius) {
    const graphics3d::MeshData3D sphere = build({{.position = {0.3F, -0.2F, 0.1F}, .radius = 0.8F, .color = {0.2F, 0.4F, 0.6F, 1.0F}}});
    ASSERT_FALSE(sphere.positions.empty());
    EXPECT_TRUE(test::MeshChecks3D::isClosed(sphere));
    for (std::size_t vertex = 0; vertex < sphere.positions.size(); ++vertex) {
        const math::Vec3 out = sphere.positions[vertex] - math::Vec3{0.3F, -0.2F, 0.1F};
        ASSERT_NEAR(out.getLength(), 0.8F, 0.005F);
        ASSERT_GT(math::Vec3::dot(sphere.normals[vertex], out.getNormalized()), 0.99F);
        ASSERT_NEAR(sphere.colors[vertex].b, 0.6F, 1e-4F);
    }
}

// The centers of the balls stand 2.2 radii apart, so the melt bridges the gap between them, and the last one carves the first.
TEST_F(Metaballs3DTest, NearBallsMeltAndANegativeOneCarves) {
    const float alone = test::MeshChecks3D::getVolume(build({{.position = {-0.55F, 0.0F, 0.0F}}}));
    std::vector<Metaballs3D::Ball> balls{{.position = {-0.55F, 0.0F, 0.0F}, .color = {1.0F, 0.0F, 0.0F, 1.0F}}, {.position = {0.55F, 0.0F, 0.0F}, .color = {0.0F, 0.0F, 1.0F, 1.0F}}};
    const graphics3d::MeshData3D melted = build(balls);
    EXPECT_TRUE(test::MeshChecks3D::isClosed(melted));
    EXPECT_GT(test::MeshChecks3D::getVolume(melted), alone * 2.1F);

    // The bridge between them passes the middle, where the two colors blend in halves.
    const auto middle = std::ranges::min_element(melted.positions, {}, [](math::Vec3 position) { return std::abs(position.x); });
    ASSERT_NEAR(middle->x, 0.0F, 0.05F);
    EXPECT_NEAR(melted.colors[static_cast<std::size_t>(middle - melted.positions.begin())].r, 0.5F, 0.1F);

    balls.push_back({.position = {-0.55F, 0.5F, 0.0F}, .strength = -1.0F});
    const graphics3d::MeshData3D carved = build(balls);
    EXPECT_TRUE(test::MeshChecks3D::isClosed(carved));
    EXPECT_LT(test::MeshChecks3D::getVolume(carved), test::MeshChecks3D::getVolume(melted) * 0.95F);
}

TEST_F(Metaballs3DTest, ABallThatLeavesTheBoxEndsFlatAndClosed) {
    const graphics3d::MeshData3D half = build({{.position = {2.0F, 0.0F, 0.0F}, .radius = 0.8F}});
    EXPECT_TRUE(test::MeshChecks3D::isClosed(half));
    EXPECT_NEAR(test::MeshChecks3D::getVolume(half), 1.0723F, 0.1F);
    EXPECT_LE(graphics3d::MeshData3D::computeBounds(half.positions).first.max.x, 2.0F);
    EXPECT_TRUE(build({{.position = {9.0F, 0.0F, 0.0F}}}).positions.empty());
}

} // namespace haylen::procedural3d
