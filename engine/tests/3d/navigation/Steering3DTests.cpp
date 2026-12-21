#include <gtest/gtest.h>

#include <vector>

#include "haylen/3d/navigation/SteeringAgent3D.hpp"
#include "haylen/3d/navigation/Wanderer3D.hpp"
#include "haylen/math/Sphere3D.hpp"

namespace haylen::navigation3d {

TEST(Steering3DTest, SeeksFleesArrivesAndSeparatesInMeters) {
    const SteeringAgent3D agent{.position = {0.0F, 0.0F, 0.0F}, .velocity = {}, .maxSpeed = 4.0F, .maxForce = 8.0F};
    EXPECT_EQ(agent.seek({0.0F, 0.0F, -10.0F}), math::Vec3(0.0F, 0.0F, -4.0F));
    EXPECT_EQ(agent.flee({0.0F, 0.0F, -10.0F}), math::Vec3(0.0F, 0.0F, 4.0F));
    EXPECT_EQ(agent.arrive({0.0F, 2.0F, 0.0F}, 4.0F), math::Vec3(0.0F, 2.0F, 0.0F));
    EXPECT_EQ(agent.arrive({0.0F, 20.0F, 0.0F}, 4.0F), math::Vec3(0.0F, 4.0F, 0.0F));

    const SteeringAgent3D moving{.position = {1.0F, 2.0F, 3.0F}, .velocity = {1.0F, 0.0F, 0.0F}, .maxSpeed = 4.0F, .maxForce = 8.0F};
    EXPECT_EQ(moving.seek({1.0F, 2.0F, 3.0F}), math::Vec3(-1.0F, 0.0F, 0.0F));

    const std::vector<math::Vec3> neighbors{{0.5F, 0.0F, 0.0F}, {0.0F, 0.0F, 0.0F}, {5.0F, 0.0F, 0.0F}};
    EXPECT_EQ(agent.separation(neighbors, 1.0F), math::Vec3(-2.0F, 0.0F, 0.0F));
    EXPECT_EQ(agent.cohesion({}), math::Vec3());
}

TEST(Steering3DTest, SwervesAroundTheSphereAheadAndReachesTargets) {
    const SteeringAgent3D flying{.position = {0.0F, 0.0F, 0.0F}, .velocity = {0.0F, 0.0F, -4.0F}, .maxSpeed = 4.0F, .maxForce = 8.0F};
    const std::vector<math::Sphere3D> rocks{{.center = {0.2F, 0.0F, -4.0F}, .radius = 1.0F}, {.center = {0.0F, 0.0F, 6.0F}, .radius = 1.0F}};
    const math::Vec3 swerve = flying.avoid(rocks, 8.0F);
    EXPECT_LT(swerve.x, 0.0F);
    EXPECT_EQ(swerve.z, 0.0F);
    EXPECT_EQ(flying.avoid(rocks, 2.0F), math::Vec3());

    SteeringAgent3D walker{.position = {}, .velocity = {}, .maxSpeed = 3.0F, .maxForce = 12.0F};
    for (int step = 0; step < 600; ++step) {
        walker.apply(walker.arrive({6.0F, 0.0F, -3.0F}, 2.0F), 1.0F / 60.0F);
    }

    EXPECT_NEAR(walker.position.x, 6.0F, 0.05F);
    EXPECT_NEAR(walker.position.z, -3.0F, 0.05F);
    EXPECT_LT(walker.velocity.getLength(), 0.05F);
}

TEST(Steering3DTest, WandersOnTheGroundDeterministicallyPerSeed) {
    const SteeringAgent3D agent{.position = {}, .velocity = {0.0F, 0.0F, -2.0F}, .maxSpeed = 3.0F, .maxForce = 8.0F};
    Wanderer3D first(7);
    Wanderer3D second(7);
    Wanderer3D other(8, {.distance = 4.0F, .radius = 2.0F, .jitter = 6.0F});
    bool diverged = false;
    for (int step = 0; step < 30; ++step) {
        const math::Vec3 force = first.steer(agent, 0.1F);
        EXPECT_EQ(force, second.steer(agent, 0.1F));
        EXPECT_EQ(force.y, 0.0F);
        diverged = diverged || force != other.steer(agent, 0.1F);
    }

    EXPECT_TRUE(diverged);
    EXPECT_EQ(other.getSettings().distance, 4.0F);
}

} // namespace haylen::navigation3d
