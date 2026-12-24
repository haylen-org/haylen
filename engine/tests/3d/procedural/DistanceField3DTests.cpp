#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

#include "haylen/3d/procedural/DistanceField3D.hpp"
#include "haylen/3d/spatial/MeshBvh3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/RayHit3D.hpp"

namespace haylen::procedural3d {

// Checks what a game asks a distance field between its edits.
class DistanceField3DTest : public ::testing::Test {
  protected:
    // A ball of 2 meters with a tunnel along `x` through its middle.
    [[nodiscard]] static DistanceField3D makeBead() {
        DistanceField3D field({.width = 25, .height = 25, .depth = 25, .origin = {-3.0F, -3.0F, -3.0F}});
        field.apply({.shape = {.radius = 2.0F}});
        field.apply({.operation = DistanceField3D::Operation::Subtract, .shape = {.kind = DistanceField3D::ShapeKind::Cylinder, .rotation = math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, math::Math::kHalfPi), .radius = 0.75F, .height = 6.0F}});
        return field;
    }
};

TEST_F(DistanceField3DTest, RaysMeetTheSolidWhereAPlayerDigs) {
    const DistanceField3D field = makeBead();
    const std::optional<math::RayHit3D> top = field.raycast({{0.0F, 8.0F, 0.0F}, {0.0F, -1.0F, 0.0F}});
    ASSERT_TRUE(top.has_value());
    EXPECT_NEAR(top->distance, 6.0F, 0.05F);
    EXPECT_GT(top->normal.y, 0.99F);

    // From inside the tunnel the ray meets its wall, along the tunnel it meets nothing, and a ray that ends before the ball stays free.
    const std::optional<math::RayHit3D> wall = field.raycast({{0.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}});
    ASSERT_TRUE(wall.has_value());
    EXPECT_NEAR(wall->distance, 0.75F, 0.05F);
    EXPECT_LT(wall->normal.y, -0.99F);
    EXPECT_FALSE(field.raycast({{-8.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}}).has_value());
    EXPECT_FALSE(field.raycast({{0.0F, 8.0F, 0.0F}, {0.0F, -1.0F, 0.0F}, 5.5F}).has_value());
}

// The arithmetic of a script may give a place that is no number, which ends no app.
TEST_F(DistanceField3DTest, HasNoDirectionAtAPlaceThatIsNoNumber) {
    EXPECT_TRUE(makeBead().getNormal({std::nanf(""), 0.0F, 0.0F}).isZero());
}

// The corners of the mesh stand on rows of samples, where a ray along the row would graze them.
TEST_F(DistanceField3DTest, TakesTheInsideOfAClosedMesh) {
    // Two octahedrons, of which the second one reaches into the first one and past the side of the field.
    constexpr float kSecond = -1.5F;
    std::vector<float> corners{2.0F, 0.0F, 0.0F, -2.0F, 0.0F, 0.0F, 0.0F, 2.0F, 0.0F, 0.0F, -2.0F, 0.0F, 0.0F, 0.0F, 2.0F, 0.0F, 0.0F, -2.0F};
    std::vector<std::uint32_t> triangles{0, 2, 4, 2, 1, 4, 1, 3, 4, 3, 0, 4, 2, 0, 5, 1, 2, 5, 3, 1, 5, 0, 3, 5};
    for (std::size_t index = 0; index < 18; ++index) {
        corners.push_back(corners[index] + (index % 3 == 0 ? kSecond : 0.0F));
    }

    for (std::size_t index = 0; index < 24; ++index) {
        triangles.push_back(triangles[index] + 6);
    }

    DistanceField3D field({.width = 25, .height = 25, .depth = 25, .origin = {-3.0F, -3.0F, -3.0F}});
    const std::uint64_t before = field.getRevision();
    ASSERT_TRUE(field.addMesh(spatial3d::MeshBvh3D(corners, triangles)).has_value());
    EXPECT_GT(field.getRevision(), before);
    for (int sample = 0; sample < 25 * 25 * 25; ++sample) {
        const math::Vec3 place = math::Vec3{static_cast<float>(sample % 25), static_cast<float>(sample / 25 % 25), static_cast<float>(sample / 625)} * 0.25F - math::Vec3{3.0F, 3.0F, 3.0F};
        const float past = std::min(std::fabs(place.x), std::fabs(place.x - kSecond)) + std::fabs(place.y) + std::fabs(place.z) - 2.0F;
        const std::optional<float> distance = field.getDistance(place);
        ASSERT_TRUE(distance.has_value());
        ASSERT_TRUE(std::fabs(past) < 0.01F || (past > 0.0F) == (*distance > 0.0F)) << place.x << ", " << place.y << ", " << place.z;
    }

    const math::Vec3 normal = field.getNormal({0.8F, 0.8F, 0.8F});
    EXPECT_NEAR(math::Vec3::dot(normal, math::Vec3{1.0F, 1.0F, 1.0F}.getNormalized()), 1.0F, 0.01F);
}

} // namespace haylen::procedural3d
