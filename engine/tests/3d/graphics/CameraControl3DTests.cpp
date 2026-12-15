#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/CameraShake3D.hpp"
#include "haylen/3d/graphics/CameraTransition3D.hpp"
#include "haylen/3d/graphics/FlyControl3D.hpp"
#include "haylen/3d/graphics/FollowControl3D.hpp"
#include "haylen/3d/graphics/OrbitControl3D.hpp"
#include "haylen/3d/graphics/RailControl3D.hpp"
#include "haylen/math/Box.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Sphere.hpp"
#include "haylen/math/Spline3D.hpp"

namespace haylen::graphics3d {

// Checks the camera controls by the input of frames: the orbit, the fly, the follow with its probe, the rail, the shake, the transition, the framing distance and the framing of a box in an area of the view.
class CameraControl3DTest : public ::testing::Test {
  protected:
    static constexpr float kFrame = 1.0F / 60.0F;

    [[nodiscard]] static Camera3D facingOrigin() {
        Camera3D camera;
        camera.position = {0.0F, 0.0F, 5.0F};
        return camera;
    }

    // The times of frames that a display shows, which vary a little from frame to frame as they do on every device.
    static constexpr std::array<float, 5> kFrameTimes = {1.0F / 60.0F, 1.0F / 57.0F, 1.0F / 63.0F, 1.0F / 59.0F, 1.0F / 61.0F};

    // Moves the camera through the control with the input for a second, then updates it without input until it rests, and expects every later frame to keep the camera bit for bit, as the effects that gather the frames of a still view need.
    static void expectHoldsStill(CameraControl3D& control, Camera3D& camera, const CameraControl3D::Input& input, const std::string& what) {
        for (int frame = 0; frame < 60; ++frame) {
            control.update(camera, input, kFrameTimes[static_cast<std::size_t>(frame) % kFrameTimes.size()]);
        }

        for (int frame = 0; frame < 2000; ++frame) {
            control.update(camera, {}, kFrameTimes[static_cast<std::size_t>(frame) % kFrameTimes.size()]);
        }

        const Camera3D rested = camera;
        int moved = 0;
        for (int frame = 0; frame < 120; ++frame) {
            control.update(camera, {}, kFrameTimes[static_cast<std::size_t>(frame) % kFrameTimes.size()]);
            moved += camera == rested ? 0 : 1;
        }

        EXPECT_EQ(moved, 0) << what;
    }

    // The sentence that framing refuses the box, the area or the padding with, or an empty one when it frames them.
    [[nodiscard]] static std::string getRefusal(const Camera3D& camera, const math::Box& box, const CameraControl3D::FramingOptions& options) {
        try {
            static_cast<void>(CameraControl3D::getFraming(camera, box, 1.0F, options));
        } catch (const std::invalid_argument& error) {
            return error.what();
        }
        return {};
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

// Every control eases its camera toward its goal and lands on the goal, so a camera that nothing moves any longer stays the same in every frame, whatever the times of the frames.
TEST_F(CameraControl3DTest, ControlsAtRestHoldTheCameraStillThroughFramesOfVaryingTimes) {
    for (const OrbitControl3D::Mode mode : {OrbitControl3D::Mode::Orbit, OrbitControl3D::Mode::Map, OrbitControl3D::Mode::Arcball, OrbitControl3D::Mode::Trackball}) {
        Camera3D camera = facingOrigin();
        OrbitControl3D orbit{OrbitControl3D::Options{.mode = mode, .target = {0.3F, 0.7F, -0.2F}}};
        orbit.attach(camera);
        expectHoldsStill(orbit, camera, {.rotate = {7.0F, 3.0F}, .pan = {2.0F, -1.0F}, .zoom = 0.1F}, std::format("The orbit control of the mode \"{}\" kept moving.", core::EnumNames<OrbitControl3D::Mode>::name(mode)));
    }

    Camera3D flying = facingOrigin();
    FlyControl3D fly{FlyControl3D::Options{.speed = 2.0F}};
    fly.attach(flying);
    expectHoldsStill(fly, flying, {.rotate = {5.0F, 2.0F}, .move = {0.3F, 0.0F, -1.0F}}, "The fly control kept moving.");

    Camera3D following = facingOrigin();
    FollowControl3D follow{FollowControl3D::Options{.target = {0.4F, 1.1F, -0.6F}, .distance = 4.0F}};
    follow.attach(following);
    expectHoldsStill(follow, following, {.rotate = {6.0F, -2.0F}, .zoom = 0.2F}, "The follow control kept moving.");

    Camera3D riding;
    const math::Spline3D path{{{0.0F, 0.0F, 0.0F}, {1.0F, 0.5F, -5.0F}, {0.0F, 1.0F, -10.0F}}};
    RailControl3D rail{path, {.speed = 2.0F}};
    rail.attach(riding);
    expectHoldsStill(rail, riding, {.move = {0.0F, 0.0F, -1.0F}}, "The rail control kept moving.");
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

// A box framed in the right half of a wide view lands inside that half with its padding, touches it along the axis that limits it, and the target sits in the middle of the half, where a frustum projection with the edges of the framing looks.
TEST_F(CameraControl3DTest, FramingFitsABoxInAnAreaOfTheViewThroughTheEdgesOfItsLens) {
    Camera3D camera;
    camera.position = {6.0F, 4.0F, 8.0F};
    camera.lookAt({});
    const math::Box box{{-1.0F, 0.0F, -0.5F}, {1.0F, 1.5F, 0.5F}};
    const math::Rect destination{0.0F, 0.0F, 1600.0F, 900.0F};
    const CameraControl3D::Framing framing = CameraControl3D::getFraming(camera, box, 16.0F / 9.0F, {.area = {0.5F, 0.0F, 0.5F, 1.0F}, .padding = 0.05F});

    camera.position = framing.position;
    camera.projection = Camera3D::Projection::Frustum;
    camera.edges = framing.edges;
    float left = destination.width;
    float right = 0.0F;
    float top = destination.height;
    float bottom = 0.0F;
    for (int corner = 0; corner < 8; ++corner) {
        const math::Vec3 point{(corner & 1) != 0 ? box.max.x : box.min.x, (corner & 2) != 0 ? box.max.y : box.min.y, (corner & 4) != 0 ? box.max.z : box.min.z};
        const math::Vec3 shown = camera.project(point, destination);
        EXPECT_GT(shown.z, 0.0F);
        left = std::min(left, shown.x);
        right = std::max(right, shown.x);
        top = std::min(top, shown.y);
        bottom = std::max(bottom, shown.y);
    }

    EXPECT_GE(left, 840.0F - 0.1F);
    EXPECT_LE(right, 1560.0F + 0.1F);
    EXPECT_GE(top, 45.0F - 0.1F);
    EXPECT_LE(bottom, 855.0F + 0.1F);
    const bool touchesAcross = std::abs(left - 840.0F) < 0.1F && std::abs(right - 1560.0F) < 0.1F;
    const bool touchesDown = std::abs(top - 45.0F) < 0.1F && std::abs(bottom - 855.0F) < 0.1F;
    EXPECT_TRUE(touchesAcross || touchesDown);

    const math::Vec3 middle = camera.project(framing.target, destination);
    EXPECT_NEAR(middle.x, 1200.0F, 0.1F);
    EXPECT_NEAR(middle.y, 450.0F, 0.1F);
    EXPECT_NEAR(middle.z, framing.distance, 1e-3F);
    EXPECT_NEAR((framing.position - framing.target).getLength(), framing.distance, 1e-3F);
}

TEST_F(CameraControl3DTest, FramingRefusesBoxesAreasAndPaddingItCannotUse) {
    const Camera3D camera;
    const math::Box box{{-1.0F, -1.0F, -1.0F}, {1.0F, 1.0F, 1.0F}};
    EXPECT_EQ(getRefusal(camera, {{1.0F, 1.0F, 1.0F}, {1.0F, 1.0F, 1.0F}}, {}), "Framing needs a box with a size, whose corners are finite numbers.");
    EXPECT_EQ(getRefusal(camera, box, {.area = {0.5F, 0.0F, 0.6F, 1.0F}}), "The area of framing must lie inside the view, from 0 to 1 along each axis, with a width and a height above 0.");
    EXPECT_EQ(getRefusal(camera, box, {.padding = 0.5F}), "The padding of framing must be a number from 0 up to below 0.5, the share of the area kept clear on each side.");
    EXPECT_EQ(getRefusal(camera, box, {}), "");
}

} // namespace haylen::graphics3d
