#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <stdexcept>

#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/CameraRig2D.hpp"
#include "haylen/2d/graphics/PixelCanvas2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"

namespace haylen::graphics2d {

class CameraRig2DTest : public ::testing::Test {
  protected:
    static constexpr math::Rect2D kScreen{0.0F, 0.0F, 200.0F, 100.0F};
};

TEST_F(CameraRig2DTest, FollowsThroughTheDeadZoneSmoothingAndLimits) {
    Camera2D camera;
    camera.limits = math::Rect2D{0.0F, 0.0F, 1000.0F, 1000.0F};
    CameraRig2D rig(CameraRig2D::Kind::Follow, camera);
    rig.deadZone = {20.0F, 20.0F};
    rig.update({5.0F, 5.0F}, 1.0F, kScreen);
    EXPECT_EQ(camera.position, math::Vec2(100.0F, 50.0F));

    // The target moves ten units each way from the goal before the view follows it.
    rig.snapTo({500.0F, 500.0F}, kScreen);
    rig.update({505.0F, 500.0F}, 1.0F, kScreen);
    EXPECT_EQ(camera.position, math::Vec2(500.0F, 500.0F));
    rig.update({600.0F, 500.0F}, 1.0F, kScreen);
    EXPECT_FLOAT_EQ(camera.position.x, 590.0F);

    rig.smoothing = CameraRig2D::Smoothing::Position;
    rig.update({700.0F, 500.0F}, 0.1F, kScreen);
    EXPECT_NEAR(camera.position.x, 590.0F + 100.0F * (1.0F - std::exp(-0.5F)), 1e-3F);
    rig.resetSmoothing(kScreen);
    EXPECT_FLOAT_EQ(camera.position.x, 690.0F);

    // With the limits in its smoothing the view eases toward the limit instead of stopping at it.
    Camera2D eased;
    eased.limits = math::Rect2D{0.0F, 0.0F, 1000.0F, 1000.0F};
    CameraRig2D easing(CameraRig2D::Kind::Follow, eased);
    easing.smoothing = CameraRig2D::Smoothing::PositionAndLimits;
    easing.snapTo({500.0F, 500.0F}, kScreen);
    easing.update({-400.0F, 500.0F}, 0.1F, kScreen);
    EXPECT_NEAR(eased.position.x, 500.0F - 400.0F * (1.0F - std::exp(-0.5F)), 1e-3F);
}

TEST_F(CameraRig2DTest, DragsInsideItsMarginsAndRestsAtTheDragOffset) {
    Camera2D camera;
    CameraRig2D rig(CameraRig2D::Kind::Follow, camera);
    rig.dragHorizontal = true;
    rig.dragMargins = {0.5F, 0.2F, 0.25F, 0.2F};
    rig.snapTo({}, kScreen);

    // Half the view is 100 units wide, so the target moves 50 units left and 25 units right freely.
    rig.update({-40.0F, 10.0F}, 1.0F, kScreen);
    EXPECT_EQ(camera.position, math::Vec2(0.0F, 10.0F));
    rig.update({-60.0F, 10.0F}, 1.0F, kScreen);
    EXPECT_FLOAT_EQ(camera.position.x, -10.0F);
    rig.update({30.0F, 10.0F}, 1.0F, kScreen);
    EXPECT_FLOAT_EQ(camera.position.x, 5.0F);

    // The vertical axis does not drag, so the target rests on the margin the offset points at.
    rig.dragOffset = {0.0F, -1.0F};
    rig.update({30.0F, 10.0F}, 1.0F, kScreen);
    EXPECT_FLOAT_EQ(camera.position.y, 0.0F);
    rig.dragOffset = {0.0F, 1.0F};
    rig.update({30.0F, 10.0F}, 1.0F, kScreen);
    EXPECT_FLOAT_EQ(camera.position.y, 20.0F);

    rig.align(kScreen);
    EXPECT_FLOAT_EQ(camera.position.x, 5.0F);
    rig.update({30.0F, 10.0F}, 1.0F, kScreen);
    EXPECT_FLOAT_EQ(camera.position.x, 30.0F);

    Camera2D still;
    still.position = {7.0F, 3.0F};
    CameraRig2D idle(CameraRig2D::Kind::Follow, still);
    idle.align(kScreen);
    idle.resetSmoothing(kScreen);
    EXPECT_EQ(still.position, math::Vec2(7.0F, 3.0F));
}

TEST_F(CameraRig2DTest, LooksAheadOfAMovingTarget) {
    Camera2D camera;
    CameraRig2D rig(CameraRig2D::Kind::Follow, camera);
    rig.lookAheadTime = 0.5F;
    rig.lookAheadSmoothingSpeed = 1000.0F;
    rig.maxLookAhead = 1000.0F;
    rig.snapTo({}, kScreen);

    for (int step = 1; step <= 10; ++step) {
        rig.update({static_cast<float>(step) * 10.0F, 0.0F}, 0.1F, kScreen);
    }

    // The target moves at 100 units per second, so the view leads it by 50 units.
    EXPECT_NEAR(camera.position.x, 150.0F, 1e-2F);
    rig.maxLookAhead = 20.0F;
    rig.update({110.0F, 0.0F}, 0.1F, kScreen);
    EXPECT_NEAR(camera.position.x, 130.0F, 1e-2F);
    rig.update({110.0F, 0.0F}, 0.0F, kScreen);
    EXPECT_NEAR(camera.position.x, 130.0F, 1e-2F);
}

TEST_F(CameraRig2DTest, FramesSeveralTargets) {
    // Padded by 10 units the points span 120 by 60 units, which fit the 200 by 100 view at a zoom of 5/3.
    Camera2D camera;
    CameraRig2D rig(CameraRig2D::Kind::Follow, camera);
    const std::array<math::Vec2, 3> points{math::Vec2{0.0F, 0.0F}, math::Vec2{100.0F, 0.0F}, math::Vec2{50.0F, 40.0F}};
    rig.frame(points, 10.0F, 1.0F, kScreen);
    EXPECT_NEAR(camera.getZoom().x, 5.0F / 3.0F, 1e-4F);
    EXPECT_EQ(camera.position, math::Vec2(50.0F, 20.0F));
    camera.setMaxZoom(1.0F);
    rig.frame(std::array<math::Vec2, 1>{math::Vec2{5.0F, 5.0F}}, 0.0F, 1.0F, kScreen);
    EXPECT_EQ(camera.getZoom(), math::Vec2(1.0F, 1.0F));
    rig.smoothing = CameraRig2D::Smoothing::Position;
    camera.setZoom({0.5F, 0.5F});
    rig.frame(points, 10.0F, 0.1F, kScreen);
    EXPECT_GT(camera.getZoom().x, 0.5F);
    EXPECT_LT(camera.getZoom().x, 1.0F);
    EXPECT_THROW(rig.frame({}, 0.0F, 1.0F, kScreen), std::invalid_argument);

    // A zoom that is not a number never reaches the camera.
    const math::Vec2 zoom = camera.getZoom();
    EXPECT_THROW(rig.frame(std::array<math::Vec2, 1>{math::Vec2{std::nanf(""), 0.0F}}, 0.0F, 1.0F, kScreen), std::invalid_argument);
    EXPECT_EQ(camera.getZoom(), zoom);

    Camera2D topLeft;
    topLeft.anchor = Camera2D::Anchor::TopLeft;
    CameraRig2D corner(CameraRig2D::Kind::Follow, topLeft);
    corner.frame(points, 10.0F, 1.0F, kScreen);
    EXPECT_NEAR(topLeft.worldToScreen({50.0F, 20.0F}, kScreen).x, 100.0F, 1e-3F);

    // Only a follow rig frames points, since the zones and the rail of the other kinds decide the view.
    CameraRig2D zones(CameraRig2D::Kind::Zones, camera);
    EXPECT_THROW(zones.frame(points, 10.0F, 1.0F, kScreen), std::logic_error);
}

TEST_F(CameraRig2DTest, HoldsTheCameraInTheZoneOfTheTargetAndEasesBetweenZones) {
    Camera2D camera;
    CameraRig2D rig(CameraRig2D::Kind::Zones, camera);
    rig.setZoneDefaults({.limits = math::Rect2D{0.0F, 0.0F, 2000.0F, 1000.0F}, .blendTime = 1.0F});
    rig.addZone({.name = "hall", .area = {0.0F, 0.0F, 400.0F, 300.0F}});
    rig.addZone({.name = "arena", .area = {400.0F, 0.0F, 600.0F, 300.0F}, .limits = math::Rect2D{400.0F, 0.0F, 600.0F, 400.0F}, .zoom = math::Vec2{0.5F, 0.5F}, .offset = {0.0F, -20.0F}});
    rig.addZone({.name = "boss", .area = {700.0F, 0.0F, 100.0F, 100.0F}, .priority = 2});

    rig.update({100.0F, 100.0F}, 0.0F, kScreen);
    ASSERT_NE(rig.getZone(), nullptr);
    EXPECT_EQ(rig.getZone()->name, "hall");
    EXPECT_EQ(camera.limits, (math::Rect2D{0.0F, 0.0F, 400.0F, 300.0F}));

    // Entering another zone eases the limits, the zoom and the offset over the blend time.
    rig.update({500.0F, 150.0F}, 0.5F, kScreen);
    ASSERT_NE(rig.getZone(), nullptr);
    EXPECT_EQ(rig.getZone()->name, "arena");
    EXPECT_NEAR(camera.getZoom().x, 0.75F, 0.001F);
    EXPECT_NEAR(camera.offset.y, -10.0F, 0.001F);
    ASSERT_TRUE(camera.limits.has_value());
    EXPECT_NEAR(camera.limits->getBottom(), 350.0F, 0.001F);
    rig.update({500.0F, 150.0F}, 0.6F, kScreen);
    EXPECT_EQ(camera.getZoom(), math::Vec2(0.5F, 0.5F));
    EXPECT_EQ(camera.limits, (math::Rect2D{400.0F, 0.0F, 600.0F, 400.0F}));

    // A zone of higher priority wins where zones overlap, and outside every zone the camera takes the limits of the rig.
    rig.update({750.0F, 50.0F}, 2.0F, kScreen);
    ASSERT_NE(rig.getZone(), nullptr);
    EXPECT_EQ(rig.getZone()->name, "boss");
    rig.update({1500.0F, 500.0F}, 2.0F, kScreen);
    EXPECT_EQ(rig.getZone(), nullptr);
    EXPECT_EQ(camera.limits, (math::Rect2D{0.0F, 0.0F, 2000.0F, 1000.0F}));
    EXPECT_EQ(camera.getZoom(), math::Vec2(1.0F, 1.0F));

    rig.removeZone("boss");
    EXPECT_EQ(rig.getZones().size(), 2U);
    rig.addZone({.name = "hall", .area = {0.0F, 0.0F, 10.0F, 10.0F}});
    EXPECT_EQ(rig.getZones().size(), 2U);
    EXPECT_THROW(rig.addZone({.name = "", .area = {0.0F, 0.0F, 1.0F, 1.0F}}), std::invalid_argument);
    EXPECT_THROW(rig.addZone({.name = "flat", .area = {0.0F, 0.0F, 0.0F, 1.0F}}), std::invalid_argument);
    EXPECT_THROW(rig.addZone({.name = "inverted", .area = {0.0F, 0.0F, 1.0F, 1.0F}, .zoom = math::Vec2{0.0F, 1.0F}}), std::invalid_argument);
    EXPECT_THROW(rig.setZoneDefaults({.blendTime = -1.0F}), std::invalid_argument);

    // Zones belong to the zones rig alone.
    CameraRig2D follow(CameraRig2D::Kind::Follow, camera);
    EXPECT_THROW(follow.addZone({.name = "hall", .area = {0.0F, 0.0F, 10.0F, 10.0F}}), std::logic_error);
    EXPECT_THROW(follow.setZoneDefaults({}), std::logic_error);
}

TEST_F(CameraRig2DTest, FollowsTheTargetAlongTheRail) {
    Camera2D camera;
    CameraRig2D rig(CameraRig2D::Kind::Rail, camera);
    EXPECT_EQ(rig.project({5.0F, 6.0F}), math::Vec2(5.0F, 6.0F));
    rig.setRail({{0.0F, 0.0F}, {100.0F, 0.0F}, {100.0F, 100.0F}});
    EXPECT_EQ(rig.project({50.0F, 30.0F}), math::Vec2(50.0F, 0.0F));
    EXPECT_NEAR(rig.project({150.0F, 60.0F}).x, 100.0F, 1e-4F);
    EXPECT_NEAR(rig.project({150.0F, 60.0F}).y, 60.0F, 1e-4F);
    EXPECT_EQ(rig.project({-50.0F, -5.0F}), math::Vec2(0.0F, 0.0F));
    rig.update({40.0F, 20.0F}, 1.0F / 60.0F, kScreen);
    EXPECT_EQ(camera.position, math::Vec2(40.0F, 0.0F));
    EXPECT_EQ(rig.getRail().size(), 3U);
    EXPECT_THROW(rig.setRail({{1.0F, 1.0F}}), std::invalid_argument);

    CameraRig2D follow(CameraRig2D::Kind::Follow, camera);
    EXPECT_THROW(follow.setRail({{0.0F, 0.0F}, {1.0F, 0.0F}}), std::logic_error);
}

TEST_F(CameraRig2DTest, DrawsTheBoxAndTheTargetItFollows) {
    test::EngineFixture fixture;
    const math::Rect2D screen = fixture.engine().getService<graphics::Viewport>().getVisibleRect();
    Camera2D camera;
    CameraRig2D rig(CameraRig2D::Kind::Follow, camera);
    rig.deadZone = {40.0F, 40.0F};

    // clang-format off
    const auto vertices = [&] {
        return test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
            engine.getService<haylen::graphics2d::Renderer2D>().beginWorld(camera);
            rig.drawDebug(engine.getService<haylen::graphics2d::Renderer2D>(), screen);
        }).vertices;
    };
    // clang-format on

    // The box is a closed stroke of five cross sections, and the cross of the target two lines of four, at four vertices a section.
    EXPECT_EQ(vertices(), 20U);
    rig.update({10.0F, 10.0F}, 0.1F, screen);
    EXPECT_EQ(vertices(), 52U);
    camera.anchor = Camera2D::Anchor::TopLeft;
    EXPECT_EQ(vertices(), 0U);
}

TEST(PixelCanvas2DTest, RendersAtWholePixelsAndShiftsByThePartBetween) {
    test::EngineFixture fixture;
    PixelCanvas2D canvas(fixture.engine().getGraphics(), 320, 180, {});
    EXPECT_EQ(canvas.getTarget().getSize(), haylen::math::Vec2(322.0F, 182.0F));
    Camera2D camera;
    camera.position = {10.25F, -3.75F};
    // clang-format off
    const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&](haylen::core::Engine& engine) {
        canvas.begin(engine.getService<haylen::graphics2d::Renderer2D>(), camera, {});
        engine.getService<haylen::graphics2d::Renderer2D>().drawRect({0.0F, 0.0F, 4.0F, 4.0F}, haylen::math::Color::white());
        engine.getService<haylen::graphics2d::Renderer2D>().beginScreen();
        canvas.draw(engine.getService<haylen::graphics2d::Renderer2D>(), {0.0F, 0.0F, 1280.0F, 720.0F});
    });
    // clang-format on
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(stats.canvases, 2U);
    EXPECT_NEAR(canvas.getFraction().x, 0.25F, 1e-5F);
    EXPECT_NEAR(canvas.getFraction().y, 0.25F, 1e-5F);

    // A step across the middle of a pixel moves the drawn view by that step, also where the border of a view from its corner shifts the pixels by one.
    camera.anchor = Camera2D::Anchor::TopLeft;
    // clang-format off
    const auto edge = [&](float x) {
        camera.position = {x, 0.0F};
        math::Rect2D bounds;
        test::FrameRenderer::renderOnce(fixture, [&](haylen::core::Engine& engine) {
            canvas.begin(engine.getService<haylen::graphics2d::Renderer2D>(), camera, {});
            bounds = engine.getService<haylen::graphics2d::Renderer2D>().getCanvasBounds();
        });
        return bounds.getLeft() + 1.0F + canvas.getFraction().x;
    };
    // clang-format on
    EXPECT_NEAR(edge(0.49F), 0.49F, 1e-5F);
    EXPECT_NEAR(edge(0.5F), 0.5F, 1e-5F);

    // A turned view keeps the border around its corner and draws without the shift.
    camera.rotation = math::Math::kHalfPi;
    camera.position = {10.25F, 20.0F};
    math::Rect2D turned;
    // clang-format off
    test::FrameRenderer::renderOnce(fixture, [&](haylen::core::Engine& engine) {
        canvas.begin(engine.getService<haylen::graphics2d::Renderer2D>(), camera, {});
        turned = engine.getService<haylen::graphics2d::Renderer2D>().getCanvasBounds();
    });
    // clang-format on
    EXPECT_NEAR(turned.getRight(), 11.0F, 1e-3F);
    EXPECT_NEAR(turned.getTop(), 19.0F, 1e-3F);
    EXPECT_EQ(canvas.getFraction(), haylen::math::Vec2(0.0F, 0.0F));

    PixelCanvas2D blocky(fixture.engine().getGraphics(), 64, 64, {.smooth = false});
    test::FrameRenderer::renderOnce(fixture, [&](haylen::core::Engine& engine) { blocky.begin(engine.getService<haylen::graphics2d::Renderer2D>(), camera, {}); });
    EXPECT_EQ(blocky.getFraction(), haylen::math::Vec2(0.0F, 0.0F));
    EXPECT_THROW(PixelCanvas2D(fixture.engine().getGraphics(), 0, 10, {}), std::invalid_argument);
}

} // namespace haylen::graphics2d
