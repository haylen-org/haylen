#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <stdexcept>

#include "haylen/2d/graphics/Camera.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/graphics/Parallax.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Ray2D.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"

namespace haylen::graphics2d {

class Camera2DTest : public ::testing::Test {
  protected:
    static constexpr math::Rect2D kScreen{0.0F, 0.0F, 200.0F, 100.0F};
};

// A camera hears from the place its view shows, its position plus its offset in the plane of the world, without its shake, with the right of the listener along `+x`.
TEST_F(Camera2DTest, GivesTheListenerOfWhatItsViewShows) {
    Camera camera;
    camera.position = {300.0F, 40.0F};
    camera.offset = {10.0F, 0.0F};
    camera.addTrauma(1.0F);
    camera.update(0.1F);

    const audio::Listener listener = camera.getAudioListener();
    EXPECT_EQ(listener.position, (math::Vec3{310.0F, 40.0F, 0.0F}));
    EXPECT_EQ(math::Vec3::cross(listener.forward, listener.up), math::Vec3::right());
    EXPECT_EQ(listener.velocity, math::Vec3{});
}

// The limits keep the view inside them, and a limit smaller than the view centers the view on it.
TEST_F(Camera2DTest, SnapsInsideItsLimits) {
    Camera camera;
    camera.limits = math::Rect2D{0.0F, 0.0F, 1000.0F, 1000.0F};
    camera.snapTo({5.0F, 5.0F}, kScreen);
    EXPECT_EQ(camera.position, math::Vec2(100.0F, 50.0F));
    EXPECT_EQ(camera.limitPosition({500.0F, 990.0F}, kScreen), math::Vec2(500.0F, 950.0F));

    camera.limits = math::Rect2D{0.0F, 0.0F, 100.0F, 50.0F};
    camera.clampToLimits(kScreen);
    EXPECT_EQ(camera.position, math::Vec2(50.0F, 25.0F));
    camera.limits.reset();
    EXPECT_EQ(camera.limitPosition({-7.0F, 3.0F}, kScreen), math::Vec2(-7.0F, 3.0F));
}

// The ray runs in the world from the middle of the view to the point under the screen point, through the viewport and the zoom.
TEST_F(Camera2DTest, GivesTheRayFromTheMiddleOfTheViewToAScreenPoint) {
    Camera camera;
    camera.position = {1000.0F, 500.0F};
    camera.viewport = math::Rect2D{400.0F, 0.0F, 400.0F, 600.0F};
    camera.setZoom({2.0F, 2.0F});
    const math::Rect2D screen{0.0F, 0.0F, 800.0F, 600.0F};

    const math::Ray2D aim = camera.screenRay({700.0F, 300.0F}, screen);
    EXPECT_NEAR(aim.origin.x, 1000.0F, 1e-3F);
    EXPECT_NEAR(aim.origin.y, 500.0F, 1e-3F);
    EXPECT_NEAR(aim.direction.x, 1.0F, 1e-5F);
    EXPECT_NEAR(aim.length, 50.0F, 1e-3F);
    EXPECT_NEAR(aim.getEndPoint().x, camera.screenToWorld({700.0F, 300.0F}, screen).x, 1e-3F);
}

TEST_F(Camera2DTest, ZoomsWithinLimitsAroundPoints) {
    Camera camera;
    camera.setZoom({2.0F, 30.0F});
    EXPECT_EQ(camera.getZoom(), math::Vec2(2.0F, 20.0F));
    camera.setMaxZoom(4.0F);
    EXPECT_EQ(camera.getZoom(), math::Vec2(2.0F, 4.0F));
    EXPECT_THROW(camera.setMinZoom(0.0F), std::invalid_argument);
    EXPECT_THROW(camera.setMinZoom(5.0F), std::invalid_argument);
    EXPECT_THROW(camera.setMaxZoom(0.01F), std::invalid_argument);
    camera.setMinZoom(0.5F);
    EXPECT_FLOAT_EQ(camera.getMinZoom(), 0.5F);
    EXPECT_FLOAT_EQ(camera.getMaxZoom(), 4.0F);

    // Zooming at a screen point keeps the world point under it in place.
    camera.setZoom({1.0F, 1.0F});
    const math::Vec2 point{150.0F, 25.0F};
    const math::Vec2 before = camera.screenToWorld(point, kScreen);
    camera.zoomAt(2.0F, point, kScreen);
    const math::Vec2 after = camera.screenToWorld(point, kScreen);
    EXPECT_EQ(camera.getZoom(), math::Vec2(2.0F, 2.0F));
    EXPECT_NEAR(after.x, before.x, 1e-3F);
    EXPECT_NEAR(after.y, before.y, 1e-3F);
}

// A zoom that is not a number would spread through every transform of the view, so it is rejected and the zoom stays as it was.
TEST_F(Camera2DTest, RejectsAZoomThatIsNotANumber) {
    Camera camera;
    camera.setZoom({2.0F, 2.0F});
    EXPECT_THROW(camera.setZoom({std::nanf(""), 1.0F}), std::invalid_argument);
    EXPECT_THROW(camera.setZoom({1.0F, std::nanf("")}), std::invalid_argument);
    EXPECT_THROW(camera.zoomAt(std::nanf(""), {100.0F, 50.0F}, kScreen), std::invalid_argument);
    EXPECT_EQ(camera.getZoom(), math::Vec2(2.0F, 2.0F));

    // Infinite zooms still stop at the limits.
    camera.setZoom({std::numeric_limits<float>::infinity(), 0.0F});
    EXPECT_EQ(camera.getZoom(), math::Vec2(camera.getMaxZoom(), camera.getMinZoom()));
}

TEST_F(Camera2DTest, AnchorsRotatesAndConvertsThroughViewports) {
    Camera camera;
    camera.setZoom({2.0F, 2.0F});
    EXPECT_EQ(camera.worldToScreen({10.0F, 0.0F}, kScreen), math::Vec2(120.0F, 50.0F));
    EXPECT_EQ(camera.viewTransform(kScreen.getSize()).apply({10.0F, 0.0F}), math::Vec2(120.0F, 50.0F));
    EXPECT_NEAR(camera.screenToWorld({120.0F, 50.0F}, kScreen).x, 10.0F, 1e-4F);
    EXPECT_EQ(camera.visibleBounds(kScreen), (math::Rect2D{-50.0F, -25.0F, 100.0F, 50.0F}));

    camera.viewport = math::Rect2D{100.0F, 0.0F, 100.0F, 100.0F};
    EXPECT_EQ(camera.worldToScreen({}, kScreen), math::Vec2(150.0F, 50.0F));
    EXPECT_EQ(camera.visibleBounds(kScreen), (math::Rect2D{-25.0F, -25.0F, 50.0F, 50.0F}));
    EXPECT_EQ(camera.getViewRect(kScreen), (math::Rect2D{100.0F, 0.0F, 100.0F, 100.0F}));

    camera.viewport.reset();
    camera.anchor = Camera::Anchor::TopLeft;
    EXPECT_EQ(camera.worldToScreen({}, kScreen), math::Vec2(0.0F, 0.0F));
    EXPECT_EQ(camera.worldToScreen({10.0F, 5.0F}, kScreen), math::Vec2(20.0F, 10.0F));

    Camera turned;
    turned.rotation = math::Math::kHalfPi;
    const math::Vec2 rotated = turned.worldToScreen({10.0F, 0.0F}, kScreen);
    EXPECT_NEAR(rotated.x, 100.0F, 1e-4F);
    EXPECT_NEAR(rotated.y, 40.0F, 1e-4F);
    turned.rotationMode = Camera::RotationMode::Upright;
    EXPECT_EQ(turned.worldToScreen({10.0F, 0.0F}, kScreen), math::Vec2(110.0F, 50.0F));

    Camera smooth;
    smooth.rotationMode = Camera::RotationMode::Smooth;
    smooth.rotation = 1.0F;
    smooth.update(0.1F);
    EXPECT_NEAR(smooth.getRenderRotation(), 1.0F - std::exp(-0.5F), 1e-4F);
    smooth.resetSmoothing();
    EXPECT_FLOAT_EQ(smooth.getRenderRotation(), 1.0F);
}

TEST_F(Camera2DTest, ShakesWithTraumaFrequencyAndDirection) {
    Camera camera;
    camera.addTrauma(0.8F);
    camera.addTrauma(0.8F);
    EXPECT_FLOAT_EQ(camera.getTrauma(), 1.0F);
    camera.update(0.1F);
    EXPECT_LT(camera.getTrauma(), 1.0F);
    EXPECT_FALSE(camera.getShakeOffset().isZero());
    EXPECT_NE(camera.getRenderRotation(), 0.0F);
    camera.setTrauma(2.0F);
    EXPECT_FLOAT_EQ(camera.getTrauma(), 1.0F);

    // A directional shake moves only along its direction and never turns the view.
    camera.setTrauma(0.0F);
    camera.shake(1.0F, {0.0F, 3.0F});
    camera.update(0.05F);
    EXPECT_FLOAT_EQ(camera.getShakeOffset().x, 0.0F);
    EXPECT_NE(camera.getShakeOffset().y, 0.0F);
    EXPECT_FLOAT_EQ(camera.getRenderRotation(), 0.0F);

    // At a frequency of zero the noise stands still, so only the fading trauma changes the offset.
    Camera frozen;
    frozen.shakeFrequency = 0.0F;
    frozen.addTrauma(1.0F);
    frozen.update(0.1F);
    const math::Vec2 first = frozen.getShakeOffset();
    frozen.update(0.1F);
    const math::Vec2 second = frozen.getShakeOffset();
    EXPECT_NEAR(second.x * 0.85F * 0.85F, first.x * 0.7F * 0.7F, 1e-4F);

    camera.pixelSnap = true;
    camera.setZoom({2.0F, 2.0F});
    camera.addTrauma(0.5F);
    camera.update(0.02F);
    const math::Vec2 snapped = camera.getRenderPosition() * camera.getZoom();
    EXPECT_FLOAT_EQ(snapped.x, std::round(snapped.x));
    camera.update(10.0F);
    EXPECT_FLOAT_EQ(camera.getTrauma(), 0.0F);
    EXPECT_TRUE(camera.getShakeOffset().isZero());
}

// A snapped view of an odd size keeps the world on whole view pixels, where its exact center would put everything half a pixel off.
TEST_F(Camera2DTest, SnapsTheCenterOfAViewOfAnOddSize) {
    Camera camera;
    camera.position = {10.0F, 20.0F};
    const math::Rect2D odd{0.0F, 0.0F, 321.0F, 181.0F};
    EXPECT_EQ(camera.worldToScreen({10.0F, 20.0F}, odd), math::Vec2(160.5F, 90.5F));

    camera.pixelSnap = true;
    const math::Vec2 point = camera.worldToScreen({13.0F, 27.0F}, odd);
    EXPECT_EQ(point, math::Vec2(163.0F, 97.0F));
    EXPECT_EQ(camera.screenToWorld(point, odd), math::Vec2(13.0F, 27.0F));
}

TEST_F(Camera2DTest, BlendsBetweenTwoViews) {
    Camera from;
    from.viewport = math::Rect2D{100.0F, 100.0F, 300.0F, 300.0F};
    Camera to;
    to.position = {100.0F, 50.0F};
    to.setZoom({4.0F, 4.0F});
    to.rotation = 1.0F;
    to.viewport = math::Rect2D{0.0F, 0.0F, 100.0F, 100.0F};

    const Camera half = Camera::blend(from, to, 0.5F);
    EXPECT_EQ(half.position, math::Vec2(50.0F, 25.0F));
    EXPECT_NEAR(half.getZoom().x, 2.0F, 1e-4F);
    EXPECT_FLOAT_EQ(half.getRenderRotation(), 0.5F);
    EXPECT_EQ(half.viewport, (math::Rect2D{50.0F, 50.0F, 200.0F, 200.0F}));
    from.viewport.reset();
    EXPECT_EQ(Camera::blend(from, to, 0.25F).viewport, to.viewport);
}

TEST_F(Camera2DTest, DrawsItsDebugShapes) {
    test::EngineFixture fixture;
    const math::Rect2D screen = fixture.engine().getService<graphics::Viewport>().getVisibleRect();
    Camera camera;
    camera.limits = math::Rect2D{-2000.0F, -2000.0F, 4000.0F, 4000.0F};

    // clang-format off
    const auto vertices = [&] {
        return test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
            engine.getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer().beginWorld(camera);
            camera.drawDebug(engine.getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer(), screen);
        }).vertices;
    };
    // clang-format on

    // The view and the limits are closed strokes of five cross sections each, at four vertices a section.
    EXPECT_EQ(vertices(), 40U);
    camera.limits.reset();
    EXPECT_EQ(vertices(), 20U);
}

TEST(Parallax2DTest, ScrollsRepeatsAndStopsOutsideItsLimits) {
    test::EngineFixture fixture;
    Parallax layer;
    layer.texture = fixture.engine().getGraphics().createTexture(graphics::Image(100, 50, math::Color::white()));
    layer.scrollScale = {0.5F, 1.0F};
    Camera camera;
    camera.position = {200.0F, 0.0F};
    EXPECT_EQ(layer.getOffset(camera), math::Vec2(100.0F, 0.0F));

    layer.autoscroll = {10.0F, 0.0F};
    layer.update(2.0F);
    EXPECT_EQ(layer.getScrolled(), math::Vec2(20.0F, 0.0F));
    EXPECT_EQ(layer.getOffset(camera), math::Vec2(120.0F, 0.0F));
    layer.limits = math::Rect2D{0.0F, 0.0F, 100.0F, 100.0F};
    EXPECT_EQ(layer.getOffset(camera), math::Vec2(70.0F, 0.0F));

    // clang-format off
    const auto sprites = [&] {
        return test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
            engine.getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer().beginWorld(camera);
            layer.draw(engine.getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer(), camera, {.layer = -1});
        }).sprites;
    };
    // clang-format on

    // The view spans x from -760 to 1160, which copies 100 units apart cover in 20 steps, and 1080 units of y take 22 rows of 50.
    EXPECT_EQ(sprites(), 1U);
    layer.repeatX = true;
    EXPECT_EQ(sprites(), 20U);
    layer.repeatY = true;
    EXPECT_EQ(sprites(), 440U);
    layer.repeatSize = {200.0F, 100.0F};
    layer.size = {150.0F, 90.0F};
    layer.source = math::Rect2D{0.0F, 0.0F, 50.0F, 50.0F};
    EXPECT_EQ(sprites(), 132U);

    Renderer2D& renderer = fixture.engine().getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer();
    layer.repeatSize = {};
    layer.size = {0.0F, 10.0F};
    fixture.engine().getService<core::SceneManager>().clear();
    renderer.beginWorld(camera);
    EXPECT_THROW(layer.draw(renderer, camera), std::invalid_argument);

    // Copies far too small to fill the view, and a scroll that is not finite, refuse to draw instead of counting copies without end.
    layer.size = {0.01F, 0.01F};
    EXPECT_THROW(layer.draw(renderer, camera), std::invalid_argument);
    layer.size = {};
    layer.update(std::numeric_limits<float>::quiet_NaN());
    EXPECT_THROW(layer.draw(renderer, camera), std::invalid_argument);
    layer.texture = {};
    EXPECT_THROW(layer.draw(renderer, camera), std::logic_error);
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::graphics2d
