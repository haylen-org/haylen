#include <gtest/gtest.h>

#include <limits>
#include <optional>
#include <stdexcept>
#include <string>

#include "3d/graphics/ObliqueView3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/PlanarCamera3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// Places points through the cameras of mirrors, refractors and portals and compares them with what the eye in front of the surface sees through it.
class PlanarCamera3DTest : public ::testing::Test {
  protected:
    static constexpr float kTolerance = 1e-3F;

    // A surface of two by two meters around the origin that faces positive z.
    static constexpr Camera3D::Screen kWall{.lowerLeft = {-1.0F, -1.0F, 0.0F}, .lowerRight = {1.0F, -1.0F, 0.0F}, .upperLeft = {-1.0F, 1.0F, 0.0F}};

    // A camera three meters in front of the wall, a little to its right, that looks at it.
    [[nodiscard]] static Camera3D inFront() {
        Camera3D camera;
        camera.position = {0.5F, 0.0F, 3.0F};
        return camera;
    }

    // The eye of the camera that looks through the surface as a window onto the point.
    [[nodiscard]] static Camera3D throughWindow(const Camera3D& camera, const Camera3D::Screen& surface) {
        Camera3D window = camera;
        window.projection = Camera3D::Projection::Screen;
        window.screen = surface;
        return window;
    }

    [[nodiscard]] static math::Vec4 clipOf(const Camera3D& camera, math::Vec3 point) {
        const math::Mat4 viewProjection = camera.getProjectionMatrix({100.0F, 100.0F}, math::Mat4::DepthRange::ZeroToOne, true) * camera.getViewMatrix();
        return viewProjection * math::Vec4::fromVec3(point, 1.0F);
    }

    [[nodiscard]] static math::Vec2 deviceOf(const Camera3D& camera, math::Vec3 point) {
        const math::Vec4 clip = clipOf(camera, point);
        return {clip.x / clip.w, clip.y / clip.w};
    }

    [[nodiscard]] static float depthOf(const Camera3D& camera, math::Vec3 point) {
        const math::Vec4 clip = clipOf(camera, point);
        return clip.z / clip.w;
    }

    static void expectDevice(math::Vec2 actual, math::Vec2 expected) {
        EXPECT_NEAR(actual.x, expected.x, kTolerance);
        EXPECT_NEAR(actual.y, expected.y, kTolerance);
    }

    static void expectKept(const Camera3D& camera, math::Vec3 point) {
        const float depth = depthOf(camera, point);
        EXPECT_GE(depth, 0.0F);
        EXPECT_LE(depth, 1.0F);
    }

    static void expectCut(const Camera3D& camera, math::Vec3 point) {
        EXPECT_GT(depthOf(camera, point), 1.0F);
    }

    [[nodiscard]] static std::string refusal(const auto& call) {
        try {
            static_cast<void>(call());
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return "";
    }
};

// The camera of a mirror sees each point where the eye sees its reflection on the mirror, turned left to right, and the oblique plane cuts what lies behind the mirror.
TEST_F(PlanarCamera3DTest, ReflectsTheViewAtTheMirror) {
    const Camera3D camera = inFront();
    const std::optional<Camera3D> reflected = PlanarCamera3D::reflect(camera, kWall);
    ASSERT_TRUE(reflected.has_value());
    EXPECT_EQ(reflected->projection, Camera3D::Projection::Screen);
    EXPECT_NEAR(reflected->position.z, -3.0F, kTolerance);

    const math::Vec3 point{-0.5F, 0.2F, 1.0F};
    const math::Vec3 image{-0.5F, 0.2F, -1.0F};
    const math::Vec2 seen = deviceOf(throughWindow(camera, kWall), image);
    expectDevice(deviceOf(*reflected, point), {-seen.x, seen.y});
    expectKept(*reflected, point);
    expectCut(*reflected, {0.0F, 0.0F, -0.5F});
}

// A plane without edges mirrors the world for every kind of camera that has one eye: each point shows turned left to right where the camera sees its mirror image, and what lies under the plane is cut away.
TEST_F(PlanarCamera3DTest, MirrorsTheWorldInAPlaneForEveryProjection) {
    const math::Plane3D water = math::Plane3D::fromPoint(math::Vec3::up(), {0.0F, 1.0F, 0.0F});
    Camera3D camera;
    camera.position = {0.5F, 3.0F, 4.0F};
    camera.lookAt({0.0F, 1.5F, -1.0F});
    for (const Camera3D::Projection projection : {Camera3D::Projection::Perspective, Camera3D::Projection::Orthographic, Camera3D::Projection::Frustum, Camera3D::Projection::Screen}) {
        camera.projection = projection;
        camera.edges = {.left = -0.5F, .right = 0.8F, .bottom = -0.6F, .top = 0.7F};
        camera.screen = {.lowerLeft = {-1.0F, 1.2F, 1.0F}, .lowerRight = {1.4F, 1.2F, 1.0F}, .upperLeft = {-1.0F, 3.0F, 1.0F}};
        const std::optional<Camera3D> reflected = PlanarCamera3D::reflect(camera, water);
        ASSERT_TRUE(reflected.has_value());
        const math::Vec2 seen = deviceOf(camera, {0.3F, 0.4F, -2.0F});
        expectDevice(deviceOf(*reflected, {0.3F, 1.6F, -2.0F}), {-seen.x, seen.y});
        expectKept(*reflected, {0.3F, 1.6F, -2.0F});
        expectCut(*reflected, {0.3F, 0.5F, -2.0F});
    }

    camera.position.y = 0.5F;
    EXPECT_FALSE(PlanarCamera3D::reflect(camera, water).has_value());
}

// A refractor shows each point behind its surface where the eye sees it at the depth that refraction gives it, such as the floor of a pool that looks closer, and cuts what lies in front of the surface.
TEST_F(PlanarCamera3DTest, RefractsTheViewThroughTheSurface) {
    const Camera3D::Screen water{.lowerLeft = {-1.0F, 0.0F, 1.0F}, .lowerRight = {1.0F, 0.0F, 1.0F}, .upperLeft = {-1.0F, 0.0F, -1.0F}};
    Camera3D camera;
    camera.position = {0.0F, 2.0F, 0.0F};
    const std::optional<Camera3D> refracted = PlanarCamera3D::refract(camera, water, 1.33F);
    ASSERT_TRUE(refracted.has_value());

    const math::Vec3 floor{0.3F, -1.33F, 0.2F};
    const math::Vec3 apparent{0.3F, -1.0F, 0.2F};
    expectDevice(deviceOf(*refracted, floor), deviceOf(throughWindow(camera, water), apparent));
    expectKept(*refracted, floor);
    expectCut(*refracted, {0.0F, 0.5F, 0.0F});

    const std::optional<Camera3D> same = PlanarCamera3D::refract(camera, water, 1.0F);
    ASSERT_TRUE(same.has_value());
    EXPECT_NEAR(same->position.y, camera.position.y, kTolerance);
    EXPECT_EQ(refusal([&] { return PlanarCamera3D::refract(camera, water, 0.0F); }), "The index of refraction of a surface must be a finite number above 0.");
    EXPECT_EQ(refusal([&] { return PlanarCamera3D::refract(camera, water, std::numeric_limits<float>::infinity()); }), "The index of refraction of a surface must be a finite number above 0.");
}

// The entrance of a portal shows what lies in front of its exit as if the exit stood where the entrance is, scaled by their widths, and cuts what lies behind the exit.
TEST_F(PlanarCamera3DTest, LooksOutOfTheExitOfAPortal) {
    const Camera3D::Screen exit{.lowerLeft = {10.0F, -2.0F, 2.0F}, .lowerRight = {10.0F, -2.0F, -2.0F}, .upperLeft = {10.0F, 2.0F, 2.0F}};
    const Camera3D camera = inFront();
    const std::optional<Camera3D> portal = PlanarCamera3D::throughPortal(camera, kWall, exit);
    ASSERT_TRUE(portal.has_value());
    EXPECT_NEAR(portal->position.x, 4.0F, kTolerance);
    EXPECT_NEAR(portal->position.y, 0.0F, kTolerance);
    EXPECT_NEAR(portal->position.z, 1.0F, kTolerance);

    const math::Vec3 point{12.0F, 1.0F, 0.5F};
    const math::Vec3 virtualPoint{0.25F, 0.5F, -1.0F};
    expectDevice(deviceOf(*portal, point), deviceOf(throughWindow(camera, kWall), virtualPoint));
    expectKept(*portal, point);
    expectCut(*portal, {9.0F, 0.0F, 0.0F});

    const Camera3D::Screen wide{.lowerLeft = {10.0F, -1.0F, 2.0F}, .lowerRight = {10.0F, -1.0F, -2.0F}, .upperLeft = {10.0F, 1.0F, 2.0F}};
    EXPECT_EQ(refusal([&] { return PlanarCamera3D::throughPortal(camera, kWall, wide); }), "The exit of a portal must have the proportions of its entrance, so the view out of it keeps its shape.");
}

// A camera behind the surface sees nothing through it, so no camera comes back.
TEST_F(PlanarCamera3DTest, GivesNoCameraBehindTheSurface) {
    Camera3D camera;
    camera.position = {0.0F, 0.0F, -2.0F};
    EXPECT_FALSE(PlanarCamera3D::reflect(camera, kWall).has_value());
    EXPECT_FALSE(PlanarCamera3D::refract(camera, kWall, 1.5F).has_value());
    EXPECT_FALSE(PlanarCamera3D::throughPortal(camera, kWall, kWall).has_value());
}

// The camera through a surface keeps the settings of the camera it starts from but those the oblique plane and the whole target rule out.
TEST_F(PlanarCamera3DTest, KeepsTheSettingsThatTheSurfaceAllows) {
    Camera3D camera = inFront();
    camera.exposure = 2.0F;
    camera.logarithmicDepth = true;
    camera.jitter = {0.25F, 0.25F};
    camera.viewport = math::Rect2D{0.5F, 0.0F, 0.5F, 1.0F};
    const std::optional<Camera3D> reflected = PlanarCamera3D::reflect(camera, kWall);
    ASSERT_TRUE(reflected.has_value());
    EXPECT_EQ(reflected->exposure, 2.0F);
    EXPECT_FALSE(reflected->logarithmicDepth);
    EXPECT_EQ(reflected->jitter.x, 0.0F);
    EXPECT_EQ(reflected->viewport.width, 1.0F);
    EXPECT_TRUE(reflected->obliquePlane.has_value());
}

// A view through a surface starts from one eye, so an orthographic camera or a camera with two eyes is refused, as a surface that is not a rectangle is.
TEST_F(PlanarCamera3DTest, RefusesCamerasAndSurfacesThatCannotLookThrough) {
    Camera3D orthographic = inFront();
    orthographic.projection = Camera3D::Projection::Orthographic;
    EXPECT_EQ(refusal([&] { return PlanarCamera3D::reflect(orthographic, kWall); }), "A camera that looks into a mirror, a refractor or a portal must have a perspective, since the view through the surface starts from its eye.");

    Camera3D stereo = inFront();
    stereo.stereo = Camera3D::Stereo{};
    EXPECT_EQ(refusal([&] { return PlanarCamera3D::throughPortal(stereo, kWall, kWall); }), "A camera with two eyes cannot look into a mirror, a refractor or a portal. Give each eye a camera of its own at the position of that eye.");

    const Camera3D::Screen slanted{.lowerLeft = {-1.0F, -1.0F, 0.0F}, .lowerRight = {1.0F, -1.0F, 0.0F}, .upperLeft = {0.0F, 1.0F, 0.0F}};
    EXPECT_FALSE(refusal([&] { return PlanarCamera3D::reflect(inFront(), slanted); }).empty());
}

// A mirror of the ground whose view ends before the ground, under a camera that looks at the sky or stands higher than it sees, shows its background alone, and a view that reaches the ground, however far the ground lies, keeps its camera.
TEST_F(PlanarCamera3DTest, ShowsTheBackgroundAloneInAViewThatEndsBeforeItsPlane) {
    constexpr math::Vec2 kSize{160.0F, 90.0F};
    const math::Plane3D ground{math::Vec3::up(), 0.0F};
    Camera3D camera;
    camera.position = {0.0F, 100.0F, 0.0F};
    camera.farPlane = 1000.0F;
    for (const Camera3D::Projection projection : {Camera3D::Projection::Perspective, Camera3D::Projection::Orthographic}) {
        camera.projection = projection;
        for (const float farPlane : {99.0F, 101.0F, 1000.0F}) {
            camera.farPlane = farPlane;
            camera.lookAt({0.0F, 0.0F, 0.0F}, math::Vec3::forward());
            const Camera3D mirrored = *PlanarCamera3D::reflect(camera, ground);
            const std::optional<Camera3D> background = ObliqueView3D::findBackgroundCamera(mirrored, kSize);
            const bool isSeen = farPlane > camera.position.y;
            EXPECT_EQ(background.has_value(), !isSeen) << farPlane;
            EXPECT_NO_THROW(static_cast<void>((background ? *background : mirrored).getProjectionMatrix(kSize, math::Mat4::DepthRange::ZeroToOne, true))) << farPlane;
        }

        camera.lookAt({0.0F, 200.0F, 0.0F}, math::Vec3::forward());
        const std::optional<Camera3D> sky = ObliqueView3D::findBackgroundCamera(*PlanarCamera3D::reflect(camera, ground), kSize);
        ASSERT_TRUE(sky.has_value());
        EXPECT_EQ(sky->layers, 0U);
    }
}

} // namespace haylen::graphics3d
