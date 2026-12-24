#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <vector>

#include "haylen/3d/navigation/NavMesh3D.hpp"
#include "haylen/3d/navigation/SourceGeometry3D.hpp"
#include "haylen/3d/navigation/TeleportArc3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/RayHit3D.hpp"
#include "support/NavMeshBackends3D.hpp"

namespace haylen::navigation3d {

// Throws arcs from the height of a hand over a world that the test casts against, and checks where they land, what they refuse and how a navigation mesh moves the landing.
class TeleportArc3DTest : public ::testing::Test {
  protected:
    // Where a segment crosses the level ground of the height, whose surface has the normal.
    [[nodiscard]] static std::optional<math::RayHit3D> castGround(const math::Ray3D& segment, float height, math::Vec3 normal) {
        const math::Vec3 end = segment.getEndPoint();
        if (segment.origin.y < height || end.y >= height) {
            return std::nullopt;
        }

        const float distance = segment.length * (segment.origin.y - height) / (segment.origin.y - end.y);
        return math::RayHit3D{.point = segment.at(distance), .normal = normal, .distance = distance, .fraction = segment.fractionAt(distance)};
    }

    // A floor of the side around the origin, as two triangles that face up.
    [[nodiscard]] static NavMesh3D floorMesh(float side) {
        const float half = side * 0.5F;
        const std::vector<math::Vec3> corners{{-half, 0.0F, -half}, {-half, 0.0F, half}, {half, 0.0F, half}, {half, 0.0F, -half}};
        const std::vector<std::uint32_t> indices{0, 1, 2, 0, 2, 3};
        SourceGeometry3D source;
        source.addMesh(corners, indices, math::Mat4::identity(), SourceGeometry3D::kGround);
        NavMeshSettings3D settings;
        settings.tileSize = 9.6F;
        settings.agentRadius = 0.4F;
        return NavMesh3D::build(test::NavMeshBackends3D::getRecast(), source, settings);
    }

    // How far a throw along the level aim from the height flies before it falls to the ground.
    [[nodiscard]] static float reach(float speed, float height) {
        return speed * std::sqrt(2.0F * height / math::Math::kStandardGravity);
    }

    const math::Ray3D aim{.origin = {0.0F, 1.5F, 0.0F}, .direction = {0.0F, 0.0F, -1.0F}};
};

TEST_F(TeleportArc3DTest, LandsOnLevelGroundWhereTheThrowFalls) {
    TeleportArc3D arc;
    const auto ground = [](const math::Ray3D& segment) { return castGround(segment, 0.0F, math::Vec3::up()); };

    ASSERT_TRUE(arc.trace(aim, ground));
    ASSERT_TRUE(arc.getLanding().has_value());
    EXPECT_NEAR(arc.getLanding()->z, -reach(8.0F, 1.5F), 0.02F);
    EXPECT_NEAR(arc.getLanding()->y, 0.0F, 1e-4F);
    ASSERT_TRUE(arc.getHit().has_value());
    EXPECT_EQ(arc.getHit()->normal, math::Vec3::up());
    ASSERT_GE(arc.getPoints().size(), 2U);
    EXPECT_EQ(arc.getPoints().front(), aim.origin);
    EXPECT_EQ(arc.getPoints().back(), *arc.getLanding());
}

TEST_F(TeleportArc3DTest, RefusesAWallAndAFlightThatMeetsNothing) {
    TeleportArc3D arc;
    const auto wall = [](const math::Ray3D& segment) { return castGround(segment, 0.0F, math::Vec3{0.0F, 0.0F, 1.0F}); };

    EXPECT_FALSE(arc.trace(aim, wall));
    EXPECT_TRUE(arc.getHit().has_value());
    EXPECT_FALSE(arc.getLanding().has_value());

    const auto nothing = [](const math::Ray3D&) { return std::optional<math::RayHit3D>{}; };
    EXPECT_FALSE(arc.trace(aim, nothing));
    EXPECT_FALSE(arc.getHit().has_value());
    EXPECT_EQ(arc.getPoints().size(), static_cast<std::size_t>(arc.getOptions().segments) + 1);
}

TEST_F(TeleportArc3DTest, LandsOnlyWhereTheNavigationMeshHoldsTheLanding) {
    const NavMesh3D mesh = floorMesh(6.0F);
    const auto ground = [](const math::Ray3D& segment) { return castGround(segment, 0.0F, math::Vec3::up()); };

    TeleportArc3D shortThrow({.speed = 3.0F});
    ASSERT_TRUE(shortThrow.trace(aim, ground, &mesh));
    ASSERT_TRUE(shortThrow.getLanding().has_value());
    EXPECT_NEAR(shortThrow.getLanding()->z, -reach(3.0F, 1.5F), 0.05F);
    EXPECT_NEAR(shortThrow.getLanding()->y, 0.0F, 0.2F);

    TeleportArc3D longThrow;
    EXPECT_FALSE(longThrow.trace(aim, ground, &mesh));
    EXPECT_TRUE(longThrow.getHit().has_value());
    EXPECT_FALSE(longThrow.getLanding().has_value());

    // The distance of the options reaches the mesh however far it is.
    longThrow.setOptions({.meshDistance = 8.0F});
    ASSERT_TRUE(longThrow.trace(aim, ground, &mesh));
    EXPECT_GT(longThrow.getLanding()->z, longThrow.getHit()->point.z + 2.0F);
}

TEST_F(TeleportArc3DTest, RefusesOptionsThatThrowNoArc) {
    EXPECT_THROW(TeleportArc3D({.speed = 0.0F}), std::invalid_argument);
    EXPECT_THROW(TeleportArc3D({.segments = TeleportArc3D::kMaxSegments + 1}), std::invalid_argument);

    TeleportArc3D arc;
    EXPECT_THROW(arc.setOptions({.maxSlope = 2.0F}), std::invalid_argument);
    EXPECT_EQ(arc.getOptions().maxSlope, TeleportArc3D::Options{}.maxSlope);
}

} // namespace haylen::navigation3d
