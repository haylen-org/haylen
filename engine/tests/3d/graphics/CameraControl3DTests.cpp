#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <limits>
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
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/PointerEmulation.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Spline3D.hpp"
#include "haylen/platform/Event.hpp"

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

    // The time of a frame that a display shows, which varies a little from frame to frame as it does on every device, through steps of the golden ratio that never repeat.
    [[nodiscard]] static float getFrameTime(int frame) {
        const double spread = std::fmod(static_cast<double>(frame) * 0.6180339887498949, 1.0);
        return static_cast<float>((0.9 + 0.2 * spread) / 60.0);
    }

    // Moves the camera through the control with the input for a second, then updates it without input until it rests, and expects every later frame to keep the camera bit for bit, as the effects that gather the frames of a still view need.
    static void expectHoldsStill(CameraControl3D& control, Camera3D& camera, const CameraControl3D::Input& input, const std::string& what) {
        for (int frame = 0; frame < 60; ++frame) {
            control.update(camera, input, getFrameTime(frame));
        }

        for (int frame = 0; frame < 2000; ++frame) {
            control.update(camera, {}, getFrameTime(frame));
        }

        const Camera3D rested = camera;
        int moved = 0;
        for (int frame = 0; frame < 120; ++frame) {
            control.update(camera, {}, getFrameTime(frame));
            moved += camera == rested ? 0 : 1;
        }

        EXPECT_EQ(moved, 0) << what;
    }

    // The sentence that framing refuses the box, the area or the padding with, or an empty one when it frames them.
    [[nodiscard]] static std::string getRefusal(const Camera3D& camera, const math::Box3D& box, const CameraControl3D::FramingOptions& options) {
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

// A finger that drives the mouse too turns a control once, and with a second finger it only pans.
TEST_F(CameraControl3DTest, ReadsAFingerThatDrivesTheMouseOnce) {
    input::Input devices;
    input::PointerEmulation emulation{devices};
    emulation.setTouchAsMouse(true);
    graphics::Viewport viewport;
    viewport.update({800.0F, 600.0F}, {800.0F, 600.0F}, viewport::ScalingPolicy::Fit);
    // clang-format off
    const auto touch = [&](platform::Event::Type type, std::uint64_t id, math::Vec2 position) {
        platform::Event event;
        event.type = type;
        event.touchCount = 1;
        event.touches[0] = {.id = id, .position = position, .changed = true};
        for (const platform::Event& converted : emulation.convert(event, viewport)) {
            devices.handleEvent(converted, viewport);
        }
    };
    // clang-format on

    touch(platform::Event::Type::TouchBegan, 1, {100.0F, 100.0F});
    devices.endFrame();
    touch(platform::Event::Type::TouchMoved, 1, {130.0F, 100.0F});
    EXPECT_EQ(CameraControl3D::readInput(devices, {}, kFrame).rotate, math::Vec2(30.0F, 0.0F));

    devices.endFrame();
    touch(platform::Event::Type::TouchBegan, 2, {230.0F, 100.0F});
    devices.endFrame();
    touch(platform::Event::Type::TouchMoved, 1, {130.0F, 120.0F});
    touch(platform::Event::Type::TouchMoved, 2, {230.0F, 120.0F});
    const CameraControl3D::Input both = CameraControl3D::readInput(devices, {}, kFrame);
    EXPECT_EQ(both.rotate, math::Vec2());
    EXPECT_EQ(both.pan, math::Vec2(0.0F, 20.0F));

    // A swipe that lands and lifts within one frame turns the control by its whole way.
    touch(platform::Event::Type::TouchEnded, 1, {130.0F, 120.0F});
    touch(platform::Event::Type::TouchEnded, 2, {230.0F, 120.0F});
    devices.endFrame();
    touch(platform::Event::Type::TouchBegan, 3, {100.0F, 100.0F});
    touch(platform::Event::Type::TouchMoved, 3, {150.0F, 100.0F});
    touch(platform::Event::Type::TouchEnded, 3, {160.0F, 100.0F});
    EXPECT_EQ(CameraControl3D::readInput(devices, {}, kFrame).rotate, math::Vec2(60.0F, 0.0F));
}

TEST_F(CameraControl3DTest, OrbitZoomMovesTowardTheTarget) {
    Camera3D camera = facingOrigin();
    OrbitControl3D orbit{OrbitControl3D::Options{.smoothing = 0.0F}};
    orbit.attach(camera);

    orbit.update(camera, {.zoom = 2.0F}, kFrame);

    EXPECT_NEAR(orbit.getDistance(), 5.0F * 0.81F, 1e-4F);
}

TEST_F(CameraControl3DTest, RefusesAnInputThatIsNoNumberAndGoesOnFromWhereItWas) {
    Camera3D camera = facingOrigin();
    OrbitControl3D orbit{OrbitControl3D::Options{}};
    orbit.attach(camera);

    // The zoom of a pinch whose fingers met in one point is the logarithm of 0 divided by 0.
    constexpr float kNoNumber = std::numeric_limits<float>::quiet_NaN();
    EXPECT_THROW(orbit.update(camera, {.zoom = kNoNumber}, kFrame), std::invalid_argument);
    EXPECT_THROW(orbit.update(camera, {.rotate = {kNoNumber, 0.0F}}, kFrame), std::invalid_argument);
    EXPECT_THROW(orbit.update(camera, {}, kNoNumber), std::invalid_argument);

    orbit.update(camera, {}, kFrame);

    EXPECT_NEAR(camera.position.z, 5.0F, 1e-4F);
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

// The head of a walk rises and sways with its steps and comes to rest where the walk took it, a control that the app moves onto its character bobs from there, and reduced motion keeps it still.
TEST_F(CameraControl3DTest, FirstPersonBobsWithItsSteps) {
    Camera3D camera = facingOrigin();
    FlyControl3D walk{FlyControl3D::Options{.mode = FlyControl3D::Mode::FirstPerson, .speed = 2.0F, .smoothing = 0.0F, .bobHeight = 0.05F, .bobSway = 0.03F}};
    walk.attach(camera);
    float highest = 0.0F;
    float widest = 0.0F;
    for (int frame = 0; frame < 120; ++frame) {
        walk.update(camera, {.move = {0.0F, 0.0F, -1.0F}}, kFrame);
        highest = std::max(highest, std::abs(camera.position.y));
        widest = std::max(widest, std::abs(camera.position.x));
    }

    EXPECT_NEAR(highest, 0.05F, 5e-3F);
    EXPECT_NEAR(widest, 0.03F, 5e-3F);
    expectHoldsStill(walk, camera, {}, "walk");
    EXPECT_NEAR(camera.position.z, 1.0F, 1e-3F);
    EXPECT_FLOAT_EQ(camera.position.y, 0.0F);

    for (int frame = 0; frame < 60; ++frame) {
        walk.setPosition({static_cast<float>(frame) * 2.0F * kFrame, 1.6F, 0.0F});
        walk.update(camera, {.reducedMotion = true}, kFrame);
        EXPECT_FLOAT_EQ(camera.position.y, 1.6F);
    }
}

// A shake moves the camera after its control placed it and never the control, so a camera that flies nowhere comes back to its place once the shake fades.
TEST_F(CameraControl3DTest, FlyKeepsItsPlaceUnderAShake) {
    Camera3D camera = facingOrigin();
    FlyControl3D fly{FlyControl3D::Options{}};
    fly.attach(camera);
    CameraShake3D shake{CameraShake3D::Options{.maxOffset = {0.5F, 0.5F, 0.5F}}};
    shake.addTrauma(1.0F);
    float farthest = 0.0F;
    for (int frame = 0; frame < 240; ++frame) {
        fly.update(camera, {}, kFrame);
        shake.apply(camera, kFrame, false);
        farthest = std::max(farthest, (camera.position - fly.getPosition()).getLength());
    }

    EXPECT_GT(farthest, 0.05F);
    EXPECT_EQ(camera.position, (math::Vec3{0.0F, 0.0F, 5.0F}));
}

// The noise of a shake repeats after 256 waves, so after ten days, a whole number of repeats, a shake moves in every frame as it did at first.
TEST_F(CameraControl3DTest, ShakesAsFinelyAfterDays) {
    const CameraShake3D::Options lasting{.decay = 0.0F};
    CameraShake3D fresh{lasting};
    CameraShake3D old{lasting};
    fresh.setTrauma(1.0F);
    old.setTrauma(1.0F);
    Camera3D unused;
    old.apply(unused, 864000.0F, false);
    for (int frame = 0; frame < 30; ++frame) {
        Camera3D expected;
        Camera3D shaken;
        fresh.apply(expected, kFrame, false);
        old.apply(shaken, kFrame, false);
        EXPECT_EQ(shaken.position, expected.position);
    }
}

// The free flight turns around the axes of the camera itself, past straight up without a stop, and rolls to its right.
TEST_F(CameraControl3DTest, FreeFlightTurnsPastTheVerticalAndRolls) {
    Camera3D camera;
    FlyControl3D fly{FlyControl3D::Options{.mode = FlyControl3D::Mode::Free, .speed = 1.0F, .rotateSpeed = 0.01F, .rollSpeed = 1.0F, .smoothing = 0.0F}};
    fly.attach(camera);
    fly.update(camera, {.rotate = {0.0F, -100.0F * math::Math::kPi}}, kFrame);
    EXPECT_NEAR(camera.getForward().z, 1.0F, 1e-4F);
    EXPECT_NEAR(camera.getUp().y, -1.0F, 1e-4F);

    fly.attach(Camera3D{});
    fly.update(camera, {.roll = 1.0F}, math::Math::kPi * 0.5F);
    EXPECT_NEAR(camera.getUp().x, 1.0F, 1e-4F);
    fly.setPosition({});
    fly.update(camera, {.move = {0.0F, 1.0F, 0.0F}}, 1.0F);
    EXPECT_NEAR(camera.position.x, 1.0F, 1e-4F);
}

// A zoom toward a point of the view keeps what lies under it at its place, in a perspective, in an orthographic view and over the ground of a map.
TEST_F(CameraControl3DTest, OrbitZoomsTowardThePointUnderThePointer) {
    const math::Rect2D view{0.0F, 0.0F, 200.0F, 100.0F};
    const math::Vec2 focus{0.75F, 0.6F};
    for (const Camera3D::Projection projection : {Camera3D::Projection::Perspective, Camera3D::Projection::Orthographic}) {
        for (const OrbitControl3D::Mode mode : {OrbitControl3D::Mode::Orbit, OrbitControl3D::Mode::Map}) {
            Camera3D camera;
            camera.position = {0.0F, 6.0F, 6.0F};
            camera.lookAt({});
            camera.projection = projection;
            OrbitControl3D orbit{OrbitControl3D::Options{.mode = mode, .smoothing = 0.0F}};
            orbit.attach(camera);
            orbit.update(camera, {}, kFrame);

            const math::Ray3D ray = camera.getRay({focus.x * view.width, focus.y * view.height}, view);
            const math::Vec3 facing = mode == OrbitControl3D::Mode::Map ? math::Vec3::up() : camera.getForward();
            const math::Vec3 under = ray.origin + ray.direction * (-math::Vec3::dot(ray.origin, facing) / math::Vec3::dot(ray.direction, facing));
            orbit.update(camera, {.zoom = 4.0F, .focus = focus, .aspect = 2.0F}, kFrame);

            const math::Vec3 seen = camera.project(under, view);
            EXPECT_NEAR(seen.x, focus.x * view.width, 0.05F);
            EXPECT_NEAR(seen.y, focus.y * view.height, 0.05F);
        }
    }
}

// An orthographic camera spans less as its orbit comes closer, and framing a box fits it in the area of the view.
TEST_F(CameraControl3DTest, OrbitZoomsAndFramesAnOrthographicView) {
    Camera3D camera = facingOrigin();
    camera.projection = Camera3D::Projection::Orthographic;
    camera.orthographicSize = 10.0F;
    OrbitControl3D orbit{OrbitControl3D::Options{.smoothing = 0.0F}};
    orbit.attach(camera);
    orbit.setDistance(2.5F);
    orbit.update(camera, {}, kFrame);
    EXPECT_NEAR(camera.orthographicSize, 5.0F, 1e-4F);

    orbit.frame(camera, {{-1.0F, -1.0F, -1.0F}, {1.0F, 1.0F, 1.0F}}, 2.0F, {.area = {0.5F, 0.0F, 0.5F, 1.0F}, .padding = 0.0F});
    orbit.update(camera, {}, kFrame);
    EXPECT_NEAR(camera.orthographicSize, 2.0F, 1e-4F);
    EXPECT_NEAR(camera.position.x, -1.0F, 1e-4F);
}

// Framing a part of the view eases the target, the distance and the edges of the camera to those of `getFraming`, and framing the whole view eases back to the perspective of the camera.
TEST_F(CameraControl3DTest, OrbitSlidesToTheFramingOfABox) {
    Camera3D camera = facingOrigin();
    OrbitControl3D orbit{OrbitControl3D::Options{.smoothing = 0.1F}};
    orbit.attach(camera);
    const math::Box3D box{{-1.0F, -1.0F, -1.0F}, {1.0F, 1.0F, 1.0F}};
    const CameraControl3D::FramingOptions beside{.area = {0.5F, 0.0F, 0.5F, 1.0F}};
    const CameraControl3D::Framing framed = CameraControl3D::getFraming(camera, box, 1.5F, beside);
    orbit.frame(camera, box, 1.5F, beside);
    orbit.update(camera, {}, kFrame);
    EXPECT_EQ(camera.projection, Camera3D::Projection::Frustum);
    EXPECT_GT(camera.edges.left, framed.edges.left);

    for (int frame = 0; frame < 600; ++frame) {
        orbit.update(camera, {}, kFrame);
    }

    EXPECT_EQ(camera.edges, framed.edges);
    EXPECT_NEAR(camera.position.x, framed.position.x, 1e-4F);
    EXPECT_NEAR(camera.position.z, framed.position.z, 1e-4F);

    orbit.frame(camera, box, 1.5F, {});
    orbit.update(camera, {}, kFrame);
    EXPECT_EQ(camera.projection, Camera3D::Projection::Frustum);
    for (int frame = 0; frame < 600; ++frame) {
        orbit.update(camera, {}, kFrame);
    }

    EXPECT_EQ(camera.projection, Camera3D::Projection::Perspective);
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

TEST_F(CameraControl3DTest, RailGoesOnFromWhereItsTargetLeftIt) {
    Camera3D camera;
    const math::Spline3D rail{{{0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, -5.0F}, {0.0F, 0.0F, -10.0F}}};
    RailControl3D control{rail, {.target = math::Vec3{2.0F, 0.0F, -7.0F}, .smoothing = 0.0F}};
    control.update(camera, {}, kFrame);
    EXPECT_NEAR(control.getDistance(), 7.0F, 1e-2F);

    control.setTarget(std::nullopt);
    control.update(camera, {}, kFrame);
    EXPECT_NEAR(camera.position.z, -7.0F, 1e-2F);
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

// A control leaves the lens of its camera alone, so the transition goes from the view of the start to the lens that the app set once, without a jump at either end, also between a physical camera and a plain one.
TEST_F(CameraControl3DTest, TransitionGlidesFromOneLensToAnother) {
    Camera3D wide;
    wide.fieldOfView = 1.4F;
    wide.exposure = 0.5F;
    Camera3D narrow;
    narrow.fieldOfView = 0.4F;
    narrow.exposure = 2.0F;
    Camera3D bright;
    bright.physical = Camera3D::Physical{.focalLength = 24.0F, .aperture = 1.0F, .shutterTime = 1.0F, .iso = 100.0F};
    Camera3D dark;
    dark.physical = Camera3D::Physical{.focalLength = 85.0F, .aperture = 2.0F, .shutterTime = 0.5F, .iso = 200.0F};
    Camera3D street;
    street.projection = Camera3D::Projection::Orthographic;
    street.orthographicSize = 4.0F;
    Camera3D city = street;
    city.orthographicSize = 40.0F;

    struct Case {
        std::string name;
        Camera3D from;
        Camera3D to;
    };
    const std::array cases{
        Case{"Two plain cameras.", wide, narrow}, Case{"Two physical cameras.", bright, dark}, Case{"A plain and a physical camera.", wide, dark}, Case{"A physical and a plain camera.", bright, narrow}, Case{"Two orthographic cameras.", street, city},
    };
    for (const Case& entry : cases) {
        SCOPED_TRACE(entry.name);
        CameraTransition3D transition{entry.from, {.duration = 0.5F}};
        Camera3D camera = entry.to;
        transition.apply(camera, 0.0F);
        EXPECT_NEAR(camera.getVerticalFieldOfView(1.5F), entry.from.getVerticalFieldOfView(1.5F), 1e-4F);
        EXPECT_NEAR(camera.getAppliedExposure() / entry.from.getAppliedExposure(), 1.0F, 1e-3F);
        EXPECT_FLOAT_EQ(camera.orthographicSize, entry.from.orthographicSize);

        while (!transition.isFinished()) {
            const float fieldOfView = camera.getVerticalFieldOfView(1.5F);
            const float exposure = camera.getAppliedExposure();
            const float size = camera.orthographicSize;
            transition.apply(camera, kFrame);
            EXPECT_NEAR(camera.getVerticalFieldOfView(1.5F), fieldOfView, 0.1F);
            EXPECT_NEAR(camera.getAppliedExposure(), exposure, 0.12F);
            EXPECT_NEAR(camera.orthographicSize, size, 2.5F);
        }

        EXPECT_FLOAT_EQ(camera.fieldOfView, entry.to.fieldOfView);
        EXPECT_FLOAT_EQ(camera.exposure, entry.to.exposure);
        EXPECT_FLOAT_EQ(camera.orthographicSize, entry.to.orthographicSize);
        EXPECT_EQ(camera.physical, entry.to.physical);
    }
}

TEST_F(CameraControl3DTest, ShakeFadesItsTraumaAndThenLeavesTheCameraStill) {
    CameraShake3D shake{CameraShake3D::Options{.decay = 2.0F}};
    shake.addTrauma(0.8F);
    shake.addTrauma(0.8F);
    EXPECT_FLOAT_EQ(shake.getTrauma(), 1.0F);

    Camera3D camera = facingOrigin();
    shake.apply(camera, 0.25F, false);
    EXPECT_NEAR(shake.getTrauma(), 0.5F, 1e-5F);

    shake.apply(camera, 1.0F, false);
    Camera3D still = facingOrigin();
    shake.apply(still, kFrame, false);
    EXPECT_FLOAT_EQ(shake.getTrauma(), 0.0F);
    EXPECT_EQ(still.position, facingOrigin().position);
}

TEST_F(CameraControl3DTest, ShakeHoldsTheCameraStillUnderReducedMotionWhileItsTraumaFades) {
    CameraShake3D shake{CameraShake3D::Options{.decay = 1.0F}};
    shake.addTrauma(1.0F);
    Camera3D camera = facingOrigin();
    shake.apply(camera, 0.25F, true);
    EXPECT_EQ(camera.position, facingOrigin().position);
    EXPECT_EQ(camera.rotation, facingOrigin().rotation);
    EXPECT_NEAR(shake.getTrauma(), 0.75F, 1e-5F);

    shake.apply(camera, kFrame, false);
    EXPECT_NE(camera.rotation, facingOrigin().rotation);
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

// A control that moves to another origin with its camera shows the same picture as one that stayed, in the middle of its motion, for every point that the controls keep.
TEST_F(CameraControl3DTest, GoOnWithoutAJumpAsTheOriginMoves) {
    constexpr math::DVec3 kOffset{64.0, 8.0, -128.0};
    // clang-format off
    const auto expectSteady = [&](CameraControl3D& stayed, CameraControl3D& moved, const std::string& what) {
        const CameraControl3D::Input input{.rotate = {7.0F, 3.0F}, .pan = {2.0F, -1.0F}, .zoom = 0.1F, .move = {0.3F, 0.0F, -1.0F}};
        Camera3D still = facingOrigin();
        Camera3D shifted = facingOrigin();
        stayed.attach(still);
        moved.attach(shifted);
        for (int frame = 0; frame < 40; ++frame) {
            if (frame == 5) {
                shifted.shiftOrigin(kOffset);
                moved.shiftOrigin(kOffset);
            }

            stayed.update(still, input, kFrame);
            moved.update(shifted, input, kFrame);
        }

        EXPECT_LT(math::Vec3::distance(kOffset.rebase(still.position), shifted.position), 1e-3F) << what;
        EXPECT_LT(math::Vec3::distance(still.getForward(), shifted.getForward()), 1e-4F) << what;
    };
    // clang-format on

    const OrbitControl3D::Options orbit{.target = {0.3F, 0.7F, -0.2F}, .targetBounds = math::Box3D{{-0.5F, 0.0F, -0.5F}, {0.5F, 1.0F, 0.5F}}};
    OrbitControl3D orbitStayed{orbit};
    OrbitControl3D orbitMoved{orbit};
    expectSteady(orbitStayed, orbitMoved, "orbit");
    const FlyControl3D::Options walk{.mode = FlyControl3D::Mode::FirstPerson, .bobHeight = 0.05F};
    FlyControl3D walkStayed{walk};
    FlyControl3D walkMoved{walk};
    expectSteady(walkStayed, walkMoved, "fly");
    const FollowControl3D::Options follow{.target = {0.4F, 1.1F, -0.6F}, .distance = 4.0F};
    FollowControl3D followStayed{follow};
    FollowControl3D followMoved{follow};
    expectSteady(followStayed, followMoved, "follow");
    const math::Spline3D path{{{0.0F, 0.0F, 0.0F}, {1.0F, 0.5F, -5.0F}, {0.0F, 1.0F, -10.0F}}};
    const RailControl3D::Options watch{.target = math::Vec3{1.0F, 2.0F, -6.0F}};
    RailControl3D railStayed{path, watch};
    RailControl3D railMoved{path, watch};
    expectSteady(railStayed, railMoved, "rail");
}

// A pan that runs far keeps the target on the edge of its bounds, so the scene never leaves the view, while the camera still turns and zooms freely.
TEST_F(CameraControl3DTest, OrbitKeepsItsTargetInsideItsBounds) {
    Camera3D camera = facingOrigin();
    OrbitControl3D orbit{OrbitControl3D::Options{.targetBounds = math::Box3D{{-1.0F, 0.0F, -1.0F}, {1.0F, 2.0F, 1.0F}}, .smoothing = 0.0F}};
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

    orbit.setTargetBounds(math::Box3D{{3.0F, 0.0F, 0.0F}, {4.0F, 1.0F, 1.0F}});
    EXPECT_EQ(orbit.getTarget(), (math::Vec3{3.0F, 0.0F, 0.5F}));
    orbit.setTargetBounds(std::nullopt);
    orbit.setTarget({-20.0F, 0.0F, 0.0F});
    EXPECT_EQ(orbit.getTarget(), (math::Vec3{-20.0F, 0.0F, 0.0F}));

    EXPECT_THROW(orbit.setTargetBounds(math::Box3D{{1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 1.0F}}), std::invalid_argument);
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
    const math::Box3D box{{-1.0F, 0.0F, -0.5F}, {1.0F, 1.5F, 0.5F}};
    const math::Rect2D destination{0.0F, 0.0F, 1600.0F, 900.0F};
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
    const math::Box3D box{{-1.0F, -1.0F, -1.0F}, {1.0F, 1.0F, 1.0F}};
    EXPECT_EQ(getRefusal(camera, {{1.0F, 1.0F, 1.0F}, {1.0F, 1.0F, 1.0F}}, {}), "Framing needs a box with a size, whose corners are finite numbers.");
    EXPECT_EQ(getRefusal(camera, box, {.area = {0.5F, 0.0F, 0.6F, 1.0F}}), "The area of framing must lie inside the view, from 0 to 1 along each axis, with a width and a height above 0.");
    EXPECT_EQ(getRefusal(camera, box, {.padding = 0.5F}), "The padding of framing must be a number from 0 up to below 0.5, the share of the area kept clear on each side.");
    EXPECT_EQ(getRefusal(camera, box, {}), "");
}

} // namespace haylen::graphics3d
