#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/audio/Listener.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Photometry.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// Places points through cameras of every projection: a cube of one meter on the screen, views that change aspect and density, rays and depths, physical cameras, oblique planes, jitter, screens that follow the head and the two eyes of a stereo camera.
class Camera3DTest : public ::testing::Test {
  protected:
    static constexpr float kTolerance = 1e-3F;

    static constexpr math::Rect2D kSquare{0.0F, 0.0F, 100.0F, 100.0F};

    // A camera five meters in front of the origin that looks at it.
    [[nodiscard]] static Camera3D facingOrigin() {
        Camera3D camera;
        camera.position = {0.0F, 0.0F, 5.0F};
        return camera;
    }

    // Returns the depth that the projection and the view give the point, after the division by w.
    [[nodiscard]] static float depthOf(const Camera3D& camera, math::Vec3 point, math::Mat4::DepthRange depthRange, bool reversedDepth) {
        const math::Mat4 viewProjection = camera.getProjectionMatrix({100.0F, 100.0F}, depthRange, reversedDepth) * camera.getViewMatrix();
        const math::Vec4 clip = viewProjection * math::Vec4::fromVec3(point, 1.0F);
        return clip.z / clip.w;
    }

    [[nodiscard]] static std::string refusal(const auto& call) {
        try {
            call();
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return "";
    }

    // Returns where the point lands in the range from -1 to 1 of the view and the projection.
    [[nodiscard]] static math::Vec2 deviceOf(const math::Mat4& projection, const math::Mat4& view, math::Vec3 point) {
        const math::Vec4 clip = projection * (view * math::Vec4::fromVec3(point, 1.0F));
        return {clip.x / clip.w, clip.y / clip.w};
    }

    static void expectDevice(math::Vec2 actual, math::Vec2 expected) {
        EXPECT_NEAR(actual.x, expected.x, kTolerance);
        EXPECT_NEAR(actual.y, expected.y, kTolerance);
    }
};

// The front face of a cube of one meter lies 4.5 meters away and its back face 5.5 meters away, so a perspective of 60 degrees shows the front corners farther out than the back ones.
TEST_F(Camera3DTest, PlacesTheCornersOfACubeOfOneMeterInAPerspective) {
    const Camera3D camera = facingOrigin();
    const float tangent = std::tan(math::Math::kPi / 6.0F);

    const math::Vec3 front = camera.project({0.5F, 0.5F, 0.5F}, kSquare);
    EXPECT_NEAR(front.x, 50.0F + 50.0F * 0.5F / (4.5F * tangent), kTolerance);
    EXPECT_NEAR(front.y, 50.0F - 50.0F * 0.5F / (4.5F * tangent), kTolerance);
    EXPECT_NEAR(front.z, 4.5F, kTolerance);

    const math::Vec3 back = camera.project({-0.5F, -0.5F, -0.5F}, kSquare);
    EXPECT_NEAR(back.x, 50.0F - 50.0F * 0.5F / (5.5F * tangent), kTolerance);
    EXPECT_NEAR(back.y, 50.0F + 50.0F * 0.5F / (5.5F * tangent), kTolerance);
    EXPECT_NEAR(back.z, 5.5F, kTolerance);
}

// An orthographic view of ten meters shows the cube one tenth of the view tall at every depth.
TEST_F(Camera3DTest, PlacesTheCornersOfACubeOfOneMeterInAnOrthographicView) {
    Camera3D camera = facingOrigin();
    camera.projection = Camera3D::Projection::Orthographic;
    camera.orthographicSize = 10.0F;

    for (const float z : {0.5F, -0.5F}) {
        const math::Vec3 corner = camera.project({0.5F, 0.5F, z}, kSquare);
        EXPECT_NEAR(corner.x, 55.0F, kTolerance);
        EXPECT_NEAR(corner.y, 45.0F, kTolerance);
        EXPECT_NEAR(corner.z, 5.0F - z, kTolerance);
    }
}

// A vertical field of view keeps what the view shows from its bottom to its top when a landscape screen turns to portrait, and a denser screen of the same shape gives the same projection.
TEST_F(Camera3DTest, KeepsTheViewWhenTheScreenTurnsAndChangesDensity) {
    Camera3D camera = facingOrigin();
    const float tangent = std::tan(math::Math::kPi / 6.0F);
    const math::Rect2D landscape{0.0F, 0.0F, 1920.0F, 1080.0F};
    const math::Rect2D portrait{0.0F, 0.0F, 1080.0F, 1920.0F};

    EXPECT_NEAR(camera.unproject({960.0F, 0.0F}, 10.0F, landscape).y, 10.0F * tangent, kTolerance);
    EXPECT_NEAR(camera.unproject({540.0F, 0.0F}, 10.0F, portrait).y, 10.0F * tangent, kTolerance);
    EXPECT_NEAR(camera.unproject({1920.0F, 540.0F}, 10.0F, landscape).x, 10.0F * tangent * 16.0F / 9.0F, kTolerance);

    const math::Mat4 points = camera.getProjectionMatrix({540.0F, 960.0F}, math::Mat4::DepthRange::ZeroToOne, true);
    const math::Mat4 pixels = camera.getProjectionMatrix({1080.0F, 1920.0F}, math::Mat4::DepthRange::ZeroToOne, true);
    EXPECT_TRUE(math::Mat4::approximately(points, pixels));

    camera.fovAxis = Camera3D::FovAxis::Horizontal;
    EXPECT_NEAR(camera.unproject({0.0F, 540.0F}, 10.0F, landscape).x, -10.0F * tangent, kTolerance);
    EXPECT_NEAR(camera.unproject({0.0F, 960.0F}, 10.0F, portrait).x, -10.0F * tangent, kTolerance);
}

// The ray through a point of the screen passes through every point of the world that lands there, and unprojecting a projected point gives it back, in every projection.
TEST_F(Camera3DTest, CastsRaysAndUnprojectsWhatItProjects) {
    Camera3D camera;
    camera.position = {3.0F, 2.0F, 6.0F};
    camera.lookAt({0.0F, 0.0F, 0.0F});
    const math::Rect2D wide{10.0F, 20.0F, 160.0F, 90.0F};

    const math::Ray3D center = camera.getRay({90.0F, 65.0F}, wide);
    EXPECT_NEAR(math::Vec3::dot(center.direction, camera.getForward()), 1.0F, kTolerance);

    for (const Camera3D::Projection projection : {Camera3D::Projection::Perspective, Camera3D::Projection::Orthographic, Camera3D::Projection::Frustum}) {
        camera.projection = projection;
        camera.edges = {.left = -0.4F, .right = 0.7F, .bottom = -0.3F, .top = 0.5F};

        const math::Vec3 point{0.4F, -0.7F, 1.2F};
        const math::Vec3 placed = camera.project(point, wide);
        const math::Ray3D ray = camera.getRay({placed.x, placed.y}, wide);
        const math::Vec3 offset = point - ray.origin;
        const math::Vec3 apart = offset - ray.direction * math::Vec3::dot(offset, ray.direction);
        EXPECT_LT(apart.getLength(), kTolerance);

        const math::Vec3 back = camera.unproject({placed.x, placed.y}, placed.z, wide);
        EXPECT_LT((back - point).getLength(), kTolerance);
    }
}

// Reversed depth puts the near plane at 1 and the far plane at 0, and the range of OpenGL without clip control runs from -1 at the near plane to 1 at the far plane.
TEST_F(Camera3DTest, GivesTheDepthOfEachGraphicsApi) {
    const Camera3D camera = facingOrigin();
    const math::Vec3 nearPoint{0.0F, 0.0F, 4.9F};
    const math::Vec3 farPoint{0.0F, 0.0F, -995.0F};

    EXPECT_NEAR(depthOf(camera, nearPoint, math::Mat4::DepthRange::ZeroToOne, true), 1.0F, kTolerance);
    EXPECT_NEAR(depthOf(camera, farPoint, math::Mat4::DepthRange::ZeroToOne, true), 0.0F, kTolerance);
    EXPECT_NEAR(depthOf(camera, nearPoint, math::Mat4::DepthRange::NegativeOneToOne, false), -1.0F, kTolerance);
    EXPECT_NEAR(depthOf(camera, farPoint, math::Mat4::DepthRange::NegativeOneToOne, false), 1.0F, kTolerance);
}

// A lens of 50 mm on the 24 mm tall full frame sensor spans 27 degrees, and f/16 at 1/100 s and ISO 100 is the exposure value of about 14.6 of a sunny day.
TEST_F(Camera3DTest, TakesTheFieldOfViewAndTheExposureOfAPhysicalCamera) {
    Camera3D camera = facingOrigin();
    EXPECT_EQ(camera.getAppliedExposure(), 1.0F);

    camera.physical = Camera3D::Physical{};
    EXPECT_NEAR(camera.getVerticalFieldOfView(1.5F), 2.0F * std::atan(12.0F / 50.0F), 1e-5F);
    EXPECT_NEAR(camera.physical->getEv100(), std::log2(25600.0F), 1e-4F);
    EXPECT_NEAR(camera.getAppliedExposure(), math::Photometry::exposure(std::log2(25600.0F)), 1e-6F);

    camera.fovAxis = Camera3D::FovAxis::Horizontal;
    EXPECT_NEAR(camera.getVerticalFieldOfView(1.5F), 2.0F * std::atan(18.0F / 50.0F / 1.5F), 1e-5F);
}

// A camera that looks along `+x` hears with its right ear toward `+z`, so the voices of the world sound where the view shows them.
TEST_F(Camera3DTest, GivesTheListenerOfAudioThatHearsWhatItSees) {
    Camera3D camera;
    camera.position = {1.0F, 2.0F, 3.0F};
    camera.lookAt({5.0F, 2.0F, 3.0F});
    const audio::Listener listener = camera.getAudioListener();
    EXPECT_EQ(listener.position, (math::Vec3{1.0F, 2.0F, 3.0F}));
    EXPECT_TRUE(math::Vec3::approximately(listener.forward, math::Vec3::right()));
    EXPECT_TRUE(math::Vec3::approximately(listener.up, math::Vec3::up()));
    EXPECT_TRUE(math::Vec3::approximately(math::Vec3::cross(listener.forward, listener.up), {0.0F, 0.0F, 1.0F}));
    EXPECT_EQ(listener.velocity, math::Vec3{});
}

// The floor of a reflection as the oblique plane keeps what lies under it and cuts what lies above it.
TEST_F(Camera3DTest, CutsTheViewAtTheObliquePlane) {
    Camera3D camera;
    camera.position = {0.0F, 2.0F, 5.0F};
    camera.lookAt({0.0F, 0.0F, 0.0F});
    camera.obliquePlane = math::Plane3D{{0.0F, -1.0F, 0.0F}, 0.0F};

    const float under = depthOf(camera, {0.0F, -0.5F, 0.0F}, math::Mat4::DepthRange::ZeroToOne, true);
    const float above = depthOf(camera, {0.0F, 0.5F, 0.0F}, math::Mat4::DepthRange::ZeroToOne, true);
    EXPECT_GE(under, 0.0F);
    EXPECT_LE(under, 1.0F);
    EXPECT_GT(above, 1.0F);
}

// A camera that looks through a screen takes its oblique plane in the axes of the screen, whatever its rotation holds.
TEST_F(Camera3DTest, CutsTheViewOfAScreenAtTheObliquePlane) {
    Camera3D camera;
    camera.projection = Camera3D::Projection::Screen;
    camera.screen = {.lowerLeft = {0.0F, -1.0F, 1.0F}, .lowerRight = {0.0F, -1.0F, -1.0F}, .upperLeft = {0.0F, 1.0F, 1.0F}};
    camera.position = {5.0F, 0.0F, 0.0F};
    camera.obliquePlane = math::Plane3D{{-1.0F, 0.0F, 0.0F}, -2.0F};

    const float kept = depthOf(camera, {1.0F, 0.0F, 0.0F}, math::Mat4::DepthRange::ZeroToOne, true);
    const float cut = depthOf(camera, {3.0F, 0.0F, 0.0F}, math::Mat4::DepthRange::ZeroToOne, true);
    EXPECT_GE(kept, 0.0F);
    EXPECT_LE(kept, 1.0F);
    EXPECT_GT(cut, 1.0F);
}

// A jitter of one pixel moves every point by one pixel of the view, whatever its depth.
TEST_F(Camera3DTest, MovesTheViewByTheJitterInPixels) {
    Camera3D camera = facingOrigin();
    const math::Mat4 still = camera.getProjectionMatrix({100.0F, 100.0F}, math::Mat4::DepthRange::ZeroToOne, true) * camera.getViewMatrix();
    camera.jitter = {1.0F, -0.5F};
    const math::Mat4 moved = camera.getProjectionMatrix({100.0F, 100.0F}, math::Mat4::DepthRange::ZeroToOne, true) * camera.getViewMatrix();

    for (const math::Vec3 point : {math::Vec3{0.3F, 0.2F, 1.0F}, math::Vec3{-2.0F, 1.0F, -30.0F}}) {
        const math::Vec3 before = still.apply(point);
        const math::Vec3 after = moved.apply(point);
        EXPECT_NEAR(after.x - before.x, 0.02F, 1e-4F);
        EXPECT_NEAR(after.y - before.y, 0.01F, 1e-4F);
    }
}

// The clip planes of a camera cut the same points of the world once the origin moved.
TEST_F(Camera3DTest, MovesItsClipPlanesWithTheOrigin) {
    Camera3D camera = facingOrigin();
    camera.clipPlanes = {{.normal = {1.0F, 0.0F, 0.0F}, .distance = 70.0F}, {.normal = {0.0F, -1.0F, 0.0F}, .distance = 2.0F}};
    camera.shiftOrigin({64.0, 8.0, 0.0});
    EXPECT_EQ(camera.clipPlanes, (std::vector<math::Plane3D>{{.normal = {1.0F, 0.0F, 0.0F}, .distance = 6.0F}, {.normal = {0.0F, -1.0F, 0.0F}, .distance = 10.0F}}));
}

// The view covers its viewport of the destination and takes the aspect of that part.
TEST_F(Camera3DTest, CoversItsViewportOfTheDestination) {
    Camera3D camera = facingOrigin();
    camera.viewport = {0.5F, 0.0F, 0.5F, 1.0F};
    const math::Rect2D destination{0.0F, 0.0F, 200.0F, 100.0F};

    const math::Rect2D area = camera.getViewArea(destination);
    EXPECT_EQ(area.x, 100.0F);
    EXPECT_EQ(area.width, 100.0F);
    EXPECT_EQ(area.height, 100.0F);

    const math::Vec3 center = camera.project({0.0F, 0.0F, 0.0F}, destination);
    EXPECT_NEAR(center.x, 150.0F, kTolerance);
    EXPECT_NEAR(center.y, 50.0F, kTolerance);
    EXPECT_NEAR(camera.project({0.5F, 0.5F, 0.5F}, destination).x - 150.0F, facingOrigin().project({0.5F, 0.5F, 0.5F}, kSquare).x - 50.0F, kTolerance);
}

// A viewport that reaches past the destination, such as a pane scrolled half off the screen, keeps the projection of its whole part.
TEST_F(Camera3DTest, KeepsTheViewOfAViewportThatReachesPastTheDestination) {
    Camera3D camera = facingOrigin();
    camera.viewport = {-0.5F, 0.0F, 1.0F, 1.0F};

    const math::Rect2D area = camera.getViewArea(kSquare);
    EXPECT_EQ(area, (math::Rect2D{-50.0F, 0.0F, 100.0F, 100.0F}));
    EXPECT_NEAR(camera.project({0.0F, 0.0F, 0.0F}, kSquare).x, 0.0F, kTolerance);
    EXPECT_NEAR(camera.getRay({0.0F, 50.0F}, kSquare).direction.x, 0.0F, kTolerance);
}

TEST_F(Camera3DTest, RefusesWhatItCannotUseWithClearSentences) {
    Camera3D camera = facingOrigin();
    camera.viewport = {0.5F, 0.0F, 0.0F, 1.0F};
    EXPECT_EQ(refusal([&] { static_cast<void>(camera.getViewArea(kSquare)); }), "The viewport and the scissor of a camera must be rectangles of finite numbers with a width and a height above 0.");
    camera.viewport = {std::numeric_limits<float>::infinity(), 0.0F, 0.5F, 1.0F};
    EXPECT_EQ(refusal([&] { static_cast<void>(camera.getViewArea(kSquare)); }), "The viewport and the scissor of a camera must be rectangles of finite numbers with a width and a height above 0.");

    camera.viewport = {0.0F, 0.0F, 1.0F, 1.0F};
    camera.fieldOfView = 4.0F;
    EXPECT_EQ(refusal([&] { static_cast<void>(camera.project({}, kSquare)); }), "The field of view of a camera must be an angle above 0 and below pi radians.");

    camera.fieldOfView = 1.0F;
    camera.exposure = 0.0F;
    EXPECT_EQ(refusal([&] { static_cast<void>(camera.getAppliedExposure()); }), "The exposure of a camera must be a finite number above 0.");

    const math::Mat4 view = camera.getViewMatrix();
    camera.rotation = {camera.rotation.x * 2.0F, camera.rotation.y * 2.0F, camera.rotation.z * 2.0F, camera.rotation.w * 2.0F};
    EXPECT_EQ(camera.getViewMatrix(), view);
    camera.rotation = {0.0F, 0.0F, 0.0F, 0.0F};
    EXPECT_EQ(refusal([&] { static_cast<void>(camera.getViewMatrix()); }), "The rotation of a camera must be a finite quaternion longer than 0.");

    camera = facingOrigin();
    camera.position.x = std::numeric_limits<float>::quiet_NaN();
    EXPECT_EQ(refusal([&] { static_cast<void>(camera.getViewMatrix()); }), "The position of a camera must hold finite numbers.");

    camera = facingOrigin();
    EXPECT_EQ(refusal([&] { camera.lookAt(camera.position); }), "A camera cannot look at its own position, so the point it looks at must lie apart from it.");
    EXPECT_EQ(refusal([&] { static_cast<void>(camera.getProjectionMatrix({0.0F, 10.0F}, math::Mat4::DepthRange::ZeroToOne, true)); }), "The view of a camera must be a finite number of pixels above 0 on both axes.");
}

// Logarithmic depth needs a far plane past a near plane above 0, where its view ends, and leaves an oblique plane out, while a camera without it takes any planes, as an orthographic camera does, which keeps the depth of clip space.
TEST_F(Camera3DTest, RefusesLogarithmicDepthWithoutAFarPlanePastTheNearOneOrWithAnObliquePlane) {
    Camera3D camera = facingOrigin();
    camera.farPlane = camera.nearPlane;
    EXPECT_NO_THROW(camera.checkLogarithmicDepth());

    camera.logarithmicDepth = true;
    EXPECT_EQ(refusal([&] { camera.checkLogarithmicDepth(); }), "A camera with logarithmic depth needs a near plane above 0 meters and a finite far plane past it, where its view ends.");

    camera.farPlane = 1000.0F;
    EXPECT_NO_THROW(camera.checkLogarithmicDepth());

    camera.obliquePlane = math::Plane3D{{0.0F, 0.0F, -1.0F}, 2.0F};
    EXPECT_EQ(refusal([&] { camera.checkLogarithmicDepth(); }), "A camera with logarithmic depth cannot take an oblique plane, since logarithmic depth replaces the depth that the oblique plane clips with.");

    camera.projection = Camera3D::Projection::Orthographic;
    camera.farPlane = camera.nearPlane;
    EXPECT_NO_THROW(camera.checkLogarithmicDepth());
}

// A camera with effects refuses an oblique plane, which bends the depth that the effects read distances from, and takes either alone.
TEST_F(Camera3DTest, RefusesEffectsWithAnObliquePlane) {
    Camera3D camera = facingOrigin();
    camera.effects = {"ambientOcclusion"};
    EXPECT_NO_THROW(camera.checkEffects());

    camera.obliquePlane = math::Plane3D{{0.0F, 0.0F, -1.0F}, 2.0F};
    EXPECT_EQ(refusal([&] { camera.checkEffects(); }), "A camera with effects cannot take an oblique plane, since the oblique plane bends the depth that the effects read the distance of each surface from.");

    camera.effects.clear();
    EXPECT_NO_THROW(camera.checkEffects());
}

// The corners of the screen land on the corners of the view wherever the eye stands in front of it, so the view follows the head, and the camera faces the screen whatever its rotation.
TEST_F(Camera3DTest, LooksThroughAScreenFromWhereTheEyeStands) {
    Camera3D camera;
    camera.projection = Camera3D::Projection::Screen;
    camera.rotation = math::Quat::fromAxisAngle(math::Vec3::up(), 1.0F);
    for (const math::Vec3 eye : {math::Vec3{0.0F, 0.0F, 2.0F}, math::Vec3{0.6F, -0.3F, 1.2F}}) {
        camera.position = eye;
        const math::Mat4 projection = camera.getProjectionMatrix({1600.0F, 900.0F}, math::Mat4::DepthRange::ZeroToOne, true);
        const math::Mat4 view = camera.getViewMatrix();
        expectDevice(deviceOf(projection, view, camera.screen.lowerLeft), {-1.0F, -1.0F});
        expectDevice(deviceOf(projection, view, camera.screen.lowerRight), {1.0F, -1.0F});
        expectDevice(deviceOf(projection, view, camera.screen.upperLeft), {-1.0F, 1.0F});
        EXPECT_NEAR(camera.getForward().z, -1.0F, kTolerance);
    }

    camera.position = {0.0F, 0.0F, -1.0F};
    EXPECT_EQ(refusal([&] { static_cast<void>(camera.getProjectionMatrix({100.0F, 100.0F}, math::Mat4::DepthRange::ZeroToOne, true)); }), "The eye of a camera with a screen projection must stand in front of its screen.");
    camera.position = {0.0F, 0.0F, 2.0F};
    camera.screen.upperLeft = {-0.5F, 0.45F, 0.0F};
    EXPECT_NE(refusal([&] { static_cast<void>(camera.getViewMatrix()); }).find("must be finite points of a rectangle"), std::string::npos);
}

// The eyes stand apart by the separation along the right axis, their views differ by that offset alone, and a point straight ahead at the convergence distance lands in the middle of both views, while a farther point lands to the right for the right eye and to the left for the left eye, and a nearer point the other way.
TEST_F(Camera3DTest, GivesEachEyeOfAStereoCameraItsOwnView) {
    Camera3D camera = facingOrigin();
    EXPECT_NE(refusal([&] { static_cast<void>(camera.getEyePosition(Camera3D::Eye::Left)); }).find("The camera has no stereo."), std::string::npos);

    camera.stereo = Camera3D::Stereo{.eyeSeparation = 0.064F, .convergence = 2.0F};
    const math::Vec3 left = camera.getEyePosition(Camera3D::Eye::Left);
    const math::Vec3 right = camera.getEyePosition(Camera3D::Eye::Right);
    EXPECT_NEAR(right.x - left.x, 0.064F, kTolerance);
    EXPECT_NEAR(left.z, 5.0F, kTolerance);
    EXPECT_NEAR(camera.getEyeViewMatrix(Camera3D::Eye::Left).getTranslation().x, 0.032F, kTolerance);
    EXPECT_NEAR(camera.getEyeViewMatrix(Camera3D::Eye::Right).getTranslation().x, -0.032F, kTolerance);

    const math::Vec2 size{1920.0F, 1080.0F};
    // clang-format off
    const auto deviceFor = [&](Camera3D::Eye eye, math::Vec3 point) {
        return deviceOf(camera.getEyeProjectionMatrix(eye, size, math::Mat4::DepthRange::ZeroToOne, true), camera.getEyeViewMatrix(eye), point);
    };
    // clang-format on
    const math::Vec3 converged{0.0F, 0.0F, 3.0F};
    expectDevice(deviceFor(Camera3D::Eye::Left, converged), {0.0F, 0.0F});
    expectDevice(deviceFor(Camera3D::Eye::Right, converged), {0.0F, 0.0F});

    const math::Vec3 far{0.0F, 0.0F, -20.0F};
    EXPECT_GT(deviceFor(Camera3D::Eye::Right, far).x, 0.0F);
    EXPECT_LT(deviceFor(Camera3D::Eye::Left, far).x, 0.0F);
    const math::Vec3 near{0.0F, 0.0F, 4.0F};
    EXPECT_LT(deviceFor(Camera3D::Eye::Right, near).x, 0.0F);
    EXPECT_GT(deviceFor(Camera3D::Eye::Left, near).x, 0.0F);

    camera.projection = Camera3D::Projection::Orthographic;
    EXPECT_NE(refusal([&] { static_cast<void>(camera.getEyeProjectionMatrix(Camera3D::Eye::Left, size, math::Mat4::DepthRange::ZeroToOne, true)); }).find("orthographic"), std::string::npos);
    camera.projection = Camera3D::Projection::Perspective;
    camera.stereo->convergence = 0.0F;
    EXPECT_NE(refusal([&] { static_cast<void>(camera.getEyePosition(Camera3D::Eye::Left)); }).find("convergence"), std::string::npos);
}

// Behind the lenses of a phone viewer each eye sees more than its half of the display shows without them, up to the widest angle of the lens, the two eyes mirror each other, and a point straight ahead of an eye lands on the center of its lens.
TEST_F(Camera3DTest, SeesThroughTheLensesOfAPhoneViewer) {
    Camera3D::Lenses lenses;
    EXPECT_FLOAT_EQ(lenses.distort(0.5F), 0.5F * (1.0F + 0.25F * 0.34F + 0.0625F * 0.55F));
    const float aspect = 2.0F;
    const Camera3D::Edges plain = lenses.getDisplayEdges(Camera3D::Eye::Left, aspect);
    const Camera3D::Edges seen = lenses.getEyeEdges(Camera3D::Eye::Left, aspect);
    const Camera3D::Edges mirrored = lenses.getEyeEdges(Camera3D::Eye::Right, aspect);
    EXPECT_NEAR(std::tan(plain.right), 0.032F / 0.039F, kTolerance);
    EXPECT_FLOAT_EQ(seen.right, lenses.fieldOfView * 0.5F);
    EXPECT_FLOAT_EQ(seen.left, -lenses.fieldOfView * 0.5F);
    EXPECT_FLOAT_EQ(mirrored.right, -seen.left);
    EXPECT_FLOAT_EQ(mirrored.left, -seen.right);

    Camera3D::Lenses wide = lenses;
    wide.fieldOfView = math::Math::kPi * 110.0F / 180.0F;
    EXPECT_NEAR(std::tan(wide.getEyeEdges(Camera3D::Eye::Left, aspect).right), lenses.distort(0.032F / 0.039F), kTolerance);

    Camera3D camera = facingOrigin();
    camera.stereo = Camera3D::Stereo{.layout = Camera3D::StereoLayout::Lenses, .lenses = lenses};
    const math::Mat4 projection = camera.getEyeProjectionMatrix(Camera3D::Eye::Left, {2000.0F, 1000.0F}, math::Mat4::DepthRange::ZeroToOne, true);
    const float width = std::tan(seen.right) - std::tan(seen.left);
    const float center = -(std::tan(seen.right) + std::tan(seen.left)) / width;
    expectDevice(deviceOf(projection, camera.getEyeViewMatrix(Camera3D::Eye::Left), {camera.getEyePosition(Camera3D::Eye::Left).x, 0.0F, 0.0F}), {center, 0.0F});

    lenses.height = 0.05F;
    EXPECT_NE(refusal([&] { static_cast<void>(lenses.getEyeEdges(Camera3D::Eye::Left, aspect)); }).find("lie outside its view"), std::string::npos);
    lenses = {.distortion = {-0.1F, 0.0F}};
    EXPECT_NE(refusal([&] { lenses.check(); }).find("\"distortion\""), std::string::npos);
}

// The two eyes of a screen projection look through the same screen, so its corners land on the corners of both views.
TEST_F(Camera3DTest, MeetsTheEyesOfAScreenProjectionAtTheScreen) {
    Camera3D camera;
    camera.projection = Camera3D::Projection::Screen;
    camera.position = {0.1F, 0.0F, 1.5F};
    camera.stereo = Camera3D::Stereo{};
    for (const Camera3D::Eye eye : {Camera3D::Eye::Left, Camera3D::Eye::Right}) {
        const math::Mat4 projection = camera.getEyeProjectionMatrix(eye, {1600.0F, 900.0F}, math::Mat4::DepthRange::NegativeOneToOne, false);
        const math::Mat4 view = camera.getEyeViewMatrix(eye);
        expectDevice(deviceOf(projection, view, camera.screen.lowerLeft), {-1.0F, -1.0F});
        expectDevice(deviceOf(projection, view, camera.screen.upperLeft), {-1.0F, 1.0F});
        expectDevice(deviceOf(projection, view, camera.screen.lowerRight), {1.0F, -1.0F});
    }
}

// A grading whose values change nothing keeps every color, a white balance at a color temperature takes the white of that light to gray, a turn of the hue by a third of a circle takes red to green, and no saturation takes a color to the gray of its luminance.
TEST_F(Camera3DTest, GradesTheLightByItsWhiteBalanceHueAndSaturation) {
    Camera3D::Grading grading;
    EXPECT_TRUE(grading.isNeutral());
    EXPECT_TRUE(math::Mat3::approximately(grading.getLightMatrix(), math::Mat3::identity(), 1e-4F));

    // The light of a lamp of 3200 kelvin is orange in sRGB, and the balance for 3200 kelvin gives it the color of the light of 6504 kelvin, which lies close to the white of sRGB.
    grading.temperature = 3200.0F;
    EXPECT_FALSE(grading.isNeutral());
    const math::Vec3 lamp = grading.getLightMatrix() * math::Vec3{1.0F, 0.5167F, 0.1942F};
    EXPECT_NEAR(lamp.x / lamp.y, 1.0596F, kTolerance);
    EXPECT_NEAR(lamp.z / lamp.y, 1.0525F, kTolerance);

    Camera3D::Grading turned;
    turned.hue = 2.0F * math::Math::kPi / 3.0F;
    const math::Vec3 red = turned.getLightMatrix() * math::Vec3{1.0F, 0.0F, 0.0F};
    EXPECT_NEAR(red.x, 0.0F, kTolerance);
    EXPECT_NEAR(red.y, 1.0F, kTolerance);
    EXPECT_NEAR(red.z, 0.0F, kTolerance);

    Camera3D::Grading gray;
    gray.saturation = 0.0F;
    const math::Vec3 flat = gray.getLightMatrix() * math::Vec3{1.0F, 0.0F, 0.0F};
    EXPECT_NEAR(flat.x, 0.2126F, kTolerance);
    EXPECT_NEAR(flat.y, 0.2126F, kTolerance);
    EXPECT_NEAR(flat.z, 0.2126F, kTolerance);
}

// Values that a grading cannot use, and a white point below the white of the screen, raise sentences that name what is wrong.
TEST_F(Camera3DTest, RefusesGradingsItCannotUse) {
    Camera3D::Grading grading;
    grading.temperature = 1000.0F;
    EXPECT_NE(refusal([&] { grading.check(); }).find("1667 to 25000 kelvin"), std::string::npos);

    grading = {};
    grading.gamma = {1.0F, 0.0F, 1.0F};
    EXPECT_NE(refusal([&] { grading.check(); }).find("its gamma above 0"), std::string::npos);

    grading = {};
    grading.contrast = 0.0F;
    EXPECT_NE(refusal([&] { grading.check(); }).find("its contrast a finite number above 0"), std::string::npos);
    EXPECT_NE(refusal([] { Camera3D::checkWhitePoint(0.5F); }).find("white point"), std::string::npos);
    EXPECT_NE(refusal([] { Camera3D::AutoExposure{.minStops = 2.0F, .maxStops = 1.0F}.check(); }).find("the least at most the most"), std::string::npos);
    EXPECT_NE(refusal([] { Camera3D::AutoExposure{.speedDown = 0.0F}.check(); }).find("stops each second above 0"), std::string::npos);
}

} // namespace haylen::graphics3d
