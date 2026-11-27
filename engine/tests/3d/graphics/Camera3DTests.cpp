#include <gtest/gtest.h>

#include <cmath>
#include <stdexcept>
#include <string>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Photometry.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// Places points through cameras of every projection: a cube of one meter on the screen, views that change aspect and density, rays and depths, physical cameras, oblique planes and jitter.
class Camera3DTest : public ::testing::Test {
  protected:
    static constexpr float kTolerance = 1e-3F;

    static constexpr math::Rect kSquare{0.0F, 0.0F, 100.0F, 100.0F};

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
    const math::Rect landscape{0.0F, 0.0F, 1920.0F, 1080.0F};
    const math::Rect portrait{0.0F, 0.0F, 1080.0F, 1920.0F};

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
    const math::Rect wide{10.0F, 20.0F, 160.0F, 90.0F};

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

// The floor of a reflection as the oblique plane keeps what lies under it and cuts what lies above it.
TEST_F(Camera3DTest, CutsTheViewAtTheObliquePlane) {
    Camera3D camera;
    camera.position = {0.0F, 2.0F, 5.0F};
    camera.lookAt({0.0F, 0.0F, 0.0F});
    camera.obliquePlane = math::Plane{{0.0F, -1.0F, 0.0F}, 0.0F};

    const float under = depthOf(camera, {0.0F, -0.5F, 0.0F}, math::Mat4::DepthRange::ZeroToOne, true);
    const float above = depthOf(camera, {0.0F, 0.5F, 0.0F}, math::Mat4::DepthRange::ZeroToOne, true);
    EXPECT_GE(under, 0.0F);
    EXPECT_LE(under, 1.0F);
    EXPECT_GT(above, 1.0F);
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

// The view covers its viewport of the destination and takes the aspect of that part.
TEST_F(Camera3DTest, CoversItsViewportOfTheDestination) {
    Camera3D camera = facingOrigin();
    camera.viewport = {0.5F, 0.0F, 0.5F, 1.0F};
    const math::Rect destination{0.0F, 0.0F, 200.0F, 100.0F};

    const math::Rect area = camera.getViewArea(destination);
    EXPECT_EQ(area.x, 100.0F);
    EXPECT_EQ(area.width, 100.0F);
    EXPECT_EQ(area.height, 100.0F);

    const math::Vec3 center = camera.project({0.0F, 0.0F, 0.0F}, destination);
    EXPECT_NEAR(center.x, 150.0F, kTolerance);
    EXPECT_NEAR(center.y, 50.0F, kTolerance);
    EXPECT_NEAR(camera.project({0.5F, 0.5F, 0.5F}, destination).x - 150.0F, facingOrigin().project({0.5F, 0.5F, 0.5F}, kSquare).x - 50.0F, kTolerance);
}

TEST_F(Camera3DTest, RefusesWhatItCannotUseWithClearSentences) {
    Camera3D camera = facingOrigin();
    camera.viewport = {0.5F, 0.0F, 0.6F, 1.0F};
    EXPECT_EQ(refusal([&] { (void)camera.getViewArea(kSquare); }), "The viewport and the scissor of a camera must be parts of its destination, from 0 to 1 on each axis, with a width and a height above 0.");

    camera.viewport = {0.0F, 0.0F, 1.0F, 1.0F};
    camera.fieldOfView = 4.0F;
    EXPECT_EQ(refusal([&] { (void)camera.project({}, kSquare); }), "The field of view of a camera must be an angle above 0 and below pi radians.");

    camera.fieldOfView = 1.0F;
    camera.exposure = 0.0F;
    EXPECT_EQ(refusal([&] { (void)camera.getAppliedExposure(); }), "The exposure of a camera must be a finite number above 0.");

    EXPECT_EQ(refusal([&] { camera.lookAt(camera.position); }), "A camera cannot look at its own position, so the point it looks at must lie apart from it.");
    EXPECT_EQ(refusal([&] { (void)camera.getProjectionMatrix({0.0F, 10.0F}, math::Mat4::DepthRange::ZeroToOne, true); }), "The view of a camera must be a finite number of pixels above 0 on both axes.");
}

} // namespace haylen::graphics3d
