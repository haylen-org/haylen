#include <gtest/gtest.h>

#include <cmath>
#include <optional>
#include <stdexcept>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/CameraShake3D.hpp"
#include "haylen/3d/graphics/CameraTransition3D.hpp"
#include "haylen/3d/graphics/FlyControl3D.hpp"
#include "haylen/3d/graphics/FollowControl3D.hpp"
#include "haylen/3d/graphics/OrbitControl3D.hpp"
#include "haylen/3d/graphics/RailControl3D.hpp"
#include "haylen/math/Box.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Sphere.hpp"
#include "haylen/math/Spline3D.hpp"

namespace haylen::graphics3d {

// Checks the camera controls by the input of frames: the orbit, the fly, the follow with its probe, the rail, the shake, the transition and the framing distance.
class CameraControl3DTest : public ::testing::Test {
  protected:
    static constexpr float kFrame = 1.0F / 60.0F;

    [[nodiscard]] static Camera3D facingOrigin() {
        Camera3D camera;
        camera.position = {0.0F, 0.0F, 5.0F};
        return camera;
    }
};

TEST_F(CameraControl3DTest, OrbitKeepsItsDistanceWhileItTurns) {
    Camera3D camera = facingOrigin();
    OrbitControl3D orbit{OrbitControl3D::Options{}};
    orbit.attach(camera);

    for (int frame = 0; frame < 120; ++frame) {
        orbit.update(camera, {.rotate = {10.0F, 2.0F}}, kFrame);
    }

    EXPECT_NEAR(camera.position.getLength(), 5.0F, 1e-3F);
    EXPECT_GT(std::abs(camera.position.x), 0.5F);
}

TEST_F(CameraControl3DTest, OrbitZoomMovesTowardTheTarget) {
    Camera3D camera = facingOrigin();
    OrbitControl3D orbit{OrbitControl3D::Options{.smoothing = 0.0F}};
    orbit.attach(camera);

    orbit.update(camera, {.zoom = 2.0F}, kFrame);

    EXPECT_NEAR(orbit.getDistance(), 5.0F * 0.81F, 1e-4F);
}

TEST_F(CameraControl3DTest, FlyMovesWhereTheCameraLooks) {
    Camera3D camera = facingOrigin();
    FlyControl3D fly{FlyControl3D::Options{.speed = 2.0F, .smoothing = 0.0F}};
    fly.attach(camera);

    for (int frame = 0; frame < 60; ++frame) {
        fly.update(camera, {.move = {0.0F, 0.0F, -1.0F}}, kFrame);
    }

    EXPECT_NEAR(camera.position.z, 3.0F, 1e-3F);
}

TEST_F(CameraControl3DTest, FollowProbeShortensTheArmAtOnce) {
    Camera3D camera = facingOrigin();
    // clang-format off
    FollowControl3D follow{FollowControl3D::Options{.distance = 4.0F, .margin = 0.2F, .probe = [](const math::Ray3D&) -> std::optional<float> {
        return 1.2F;
    }}};
    // clang-format on
    follow.attach(camera);

    follow.update(camera, {}, kFrame);

    EXPECT_NEAR(follow.getArmLength(), 1.0F, 1e-4F);
}

TEST_F(CameraControl3DTest, RailAdvancesAlongItsCurve) {
    Camera3D camera;
    const math::Spline3D rail{{{0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, -5.0F}, {0.0F, 0.0F, -10.0F}}};
    RailControl3D control{rail, {.speed = 2.0F}};
    control.attach(camera);

    for (int frame = 0; frame < 60; ++frame) {
        control.update(camera, {.move = {0.0F, 0.0F, -1.0F}}, kFrame);
    }

    EXPECT_NEAR(control.getDistance(), 2.0F, 1e-3F);
    EXPECT_LT(camera.position.z, 0.0F);
}

TEST_F(CameraControl3DTest, TransitionEndsAtTheCameraItEases) {
    Camera3D from = facingOrigin();
    CameraTransition3D transition{from, {.duration = 0.5F}};
    Camera3D camera;
    camera.position = {3.0F, 0.0F, 0.0F};

    for (int frame = 0; frame < 40; ++frame) {
        Camera3D goal = camera;
        transition.apply(goal, kFrame);
        if (frame == 0) {
            EXPECT_GT(goal.position.z, 4.0F);
        }
        if (transition.isFinished()) {
            EXPECT_FLOAT_EQ(goal.position.x, 3.0F);
            break;
        }
    }

    EXPECT_TRUE(transition.isFinished());
    EXPECT_FLOAT_EQ(transition.getProgress(), 1.0F);
}

TEST_F(CameraControl3DTest, ShakeFadesItsTraumaAndThenLeavesTheCameraStill) {
    CameraShake3D shake{CameraShake3D::Options{.decay = 2.0F}};
    shake.addTrauma(0.8F);
    shake.addTrauma(0.8F);
    EXPECT_FLOAT_EQ(shake.getTrauma(), 1.0F);

    Camera3D camera = facingOrigin();
    shake.apply(camera, 0.25F);
    EXPECT_NEAR(shake.getTrauma(), 0.5F, 1e-5F);

    shake.apply(camera, 1.0F);
    Camera3D still = facingOrigin();
    shake.apply(still, kFrame);
    EXPECT_FLOAT_EQ(shake.getTrauma(), 0.0F);
    EXPECT_EQ(still.position, facingOrigin().position);
}

// A pan that runs far keeps the target on the edge of its bounds, so the scene never leaves the view, while the camera still turns and zooms freely.
TEST_F(CameraControl3DTest, OrbitKeepsItsTargetInsideItsBounds) {
    Camera3D camera = facingOrigin();
    OrbitControl3D orbit{OrbitControl3D::Options{.targetBounds = math::Box{{-1.0F, 0.0F, -1.0F}, {1.0F, 2.0F, 1.0F}}, .smoothing = 0.0F}};
    orbit.attach(camera);

    for (int frame = 0; frame < 60; ++frame) {
        orbit.update(camera, {.pan = {-400.0F, 300.0F}, .move = {0.0F, 0.0F, 1.0F}}, kFrame);
    }
    EXPECT_NEAR(orbit.getTarget().x, 1.0F, 1e-5F);
    EXPECT_NEAR(orbit.getTarget().y, 2.0F, 1e-5F);
    EXPECT_NEAR(orbit.getTarget().z, 1.0F, 1e-5F);
    EXPECT_NEAR((camera.position - orbit.getTarget()).getLength(), orbit.getDistance(), 1e-3F);

    orbit.setTarget({5.0F, -3.0F, 0.5F});
    EXPECT_EQ(orbit.getTarget(), (math::Vec3{1.0F, 0.0F, 0.5F}));

    orbit.setTargetBounds(math::Box{{3.0F, 0.0F, 0.0F}, {4.0F, 1.0F, 1.0F}});
    EXPECT_EQ(orbit.getTarget(), (math::Vec3{3.0F, 0.0F, 0.5F}));
    orbit.setTargetBounds(std::nullopt);
    orbit.setTarget({-20.0F, 0.0F, 0.0F});
    EXPECT_EQ(orbit.getTarget(), (math::Vec3{-20.0F, 0.0F, 0.0F}));

    EXPECT_THROW(orbit.setTargetBounds(math::Box{{1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 1.0F}}), std::invalid_argument);
}

TEST_F(CameraControl3DTest, FramingDistanceFitsTheSphereInTheNarrowAngle) {
    const Camera3D camera;
    const float wide = CameraControl3D::getFramingDistance(camera, {{}, 1.0F}, 2.0F, 0.0F);
    const float tall = CameraControl3D::getFramingDistance(camera, {{}, 1.0F}, 0.5F, 0.0F);

    EXPECT_GT(tall, wide);
    EXPECT_NEAR(CameraControl3D::getFramingDistance(camera, {{}, 1.0F}, 2.0F, 0.5F), wide * 1.5F, 1e-4F);
}

} // namespace haylen::graphics3d
