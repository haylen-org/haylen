#include <gtest/gtest.h>

#include <optional>

#include "haylen/3d/procedural/DistanceField3D.hpp"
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

} // namespace haylen::procedural3d
