#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "2d/graphics/BlurPyramid2D.hpp"
#include "haylen/2d/graphics/BlurMap2D.hpp"
#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Glass2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "support/AllocationTracker.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"

namespace haylen::graphics2d {

class Glass2DTest : public ::testing::Test {
  protected:
    // Runs the call and records the message of what it throws, or an empty message when it throws nothing.
    static void record(std::vector<std::string>& errors, const std::function<void()>& call) {
        try {
            call();
            errors.emplace_back();
        } catch (const std::exception& error) {
            errors.emplace_back(error.what());
        }
    }

    // A camera that shows a render target with the world origin at its top-left corner, one unit to a pixel.
    [[nodiscard]] static Camera2D topLeft() {
        Camera2D camera;
        camera.anchor = Camera2D::Anchor::TopLeft;
        return camera;
    }

    test::EngineFixture fixture;
    Camera2D camera;
};

// The screen draws into an image of its own while its canvases hold glass, so the glass reads what every canvas before it drew. A blur of 16 pixels shrinks to half the size and to a quarter, where it blurs across and down, grows back and reaches the image of the glass.
TEST_F(Glass2DTest, ReadsTheScreenThroughAnImageOfItsOwn) {
    // clang-format off
    const Renderer2D::Stats plain = test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginWorld(camera);
        renderer.drawRect({-200.0F, -200.0F, 400.0F, 400.0F}, math::Color::white());
    });
    const Renderer2D::Stats glassy = test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginWorld(camera);
        renderer.drawRect({-200.0F, -200.0F, 400.0F, 400.0F}, math::Color::white());
        renderer.beginScreen();
        renderer.drawGlass({.bounds = {100.0F, 100.0F, 400.0F, 120.0F}, .radii = {24.0F, 24.0F, 24.0F, 24.0F}}, {.blur = 16.0F, .rim = 0.5F, .refraction = 8.0F});
    });
    const Renderer2D::Stats sharp = test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginScreen();
        renderer.drawGlass({.bounds = {100.0F, 100.0F, 400.0F, 120.0F}}, {.blur = 0.0F});
    });
    // clang-format on
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(plain.passes, 0U);
    EXPECT_EQ(glassy.passes, 7U);

    // A glass without a blur copies what lies behind it in one pass.
    EXPECT_EQ(sharp.passes, 2U);
}

// A render target canvas holds what its glass reads, so the screen keeps drawing into the swapchain. A blur of 8 pixels spans 4 texels at half the size, where it blurs at once.
TEST_F(Glass2DTest, ReadsARenderTargetCanvasWhereItDraws) {
    const graphics::RenderTarget target = fixture.engine().getGraphics().createRenderTarget(256, 256);
    // clang-format off
    const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginTarget(target, topLeft(), {.clear = math::Color::black()});
        renderer.drawCircle({128.0F, 128.0F}, 60.0F, math::Color::white());
        renderer.drawGlass({.bounds = {32.0F, 96.0F, 192.0F, 64.0F}}, {.blur = 8.0F});
        renderer.drawCircle({128.0F, 128.0F}, 10.0F, math::Color::white(), {.layer = 1});
    });
    // clang-format on
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(stats.passes, 6U);
    EXPECT_EQ(stats.drawCalls, 7U);
}

// Glass draws share one end of the pass of their destination while nothing drawn since then reaches what they read, so a bar at the top and a bar at the bottom end it once with a title between them. A glass over another glass, or after a draw whose reach the renderer cannot tell, ends it again.
TEST_F(Glass2DTest, SharesOneEndOfThePassWhileNothingDrawnSinceReachesWhatTheyRead) {
    const graphics::RenderTarget target = fixture.engine().getGraphics().createRenderTarget(512, 512);
    const graphics::Texture white = fixture.engine().getGraphics().getWhiteTexture();
    // clang-format off
    const auto passes = [&](const std::function<void(core::Engine&, Renderer2D&)>& between, const Shape2D& second) {
        const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
            Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
            renderer.beginTarget(target, topLeft(), {.clear = math::Color::black()});
            renderer.drawCircle({256.0F, 256.0F}, 200.0F, math::Color::white());
            renderer.drawGlass({.bounds = {0.0F, 0.0F, 512.0F, 48.0F}}, {.blur = 8.0F});
            between(engine, renderer);
            renderer.drawGlass(second, {.blur = 8.0F});
        });
        EXPECT_EQ(fixture.engine().getError(), nullptr);
        return stats.passes;
    };
    const Shape2D bottom{.bounds = {0.0F, 464.0F, 512.0F, 48.0F}};
    const std::size_t shared = passes([](core::Engine& engine, Renderer2D& renderer) { renderer.drawText(*engine.getService<text::FontLibrary>().getDefaultFont(), "Title", {16.0F, 12.0F}, {.size = 20.0F}); }, bottom);
    const std::size_t single = passes([](core::Engine&, Renderer2D&) {}, {.bounds = {600.0F, 0.0F, 48.0F, 48.0F}});
    const std::size_t stacked = passes([](core::Engine&, Renderer2D&) {}, {.bounds = {0.0F, 24.0F, 512.0F, 48.0F}});
    const std::size_t unknown = passes([&white](core::Engine&, Renderer2D& renderer) { renderer.drawImageBlend({.from = white, .to = white, .area = {0.0F, 200.0F, 64.0F, 64.0F}}); }, bottom);
    // clang-format on
    EXPECT_EQ(shared, single);
    EXPECT_GT(stacked, shared);
    EXPECT_EQ(unknown, stacked);
}

// A glass that its clip hides reads nothing and keeps the pass of its canvas.
TEST_F(Glass2DTest, SkipsAGlassOutsideItsClip) {
    const graphics::RenderTarget target = fixture.engine().getGraphics().createRenderTarget(256, 256);
    // clang-format off
    const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginTarget(target, topLeft());
        renderer.pushClip({0.0F, 0.0F, 64.0F, 64.0F});
        renderer.drawGlass({.bounds = {128.0F, 128.0F, 64.0F, 64.0F}}, {});
        renderer.popClip();
    });
    // clang-format on
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(stats.passes, 1U);
}

TEST_F(Glass2DTest, RejectsWhatAGlassCannotDraw) {
    std::vector<std::string> errors;
    const graphics::Texture white = fixture.engine().getGraphics().getWhiteTexture();
    // clang-format off
    test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginScreen();
        record(errors, [&renderer, &white] { renderer.drawGlass({.bounds = {0.0F, 0.0F, 8.0F, 8.0F}, .texture = white}, {}); });
        record(errors, [&renderer] { renderer.drawGlass({.bounds = {0.0F, 0.0F, 8.0F, 8.0F}, .softness = -1.0F}, {}); });
        record(errors, [&renderer] { renderer.drawGlass({.bounds = {0.0F, 0.0F, 8.0F, 8.0F}}, {.blur = -1.0F}); });
        record(errors, [&renderer] { renderer.drawGlass({.bounds = {0.0F, 0.0F, 8.0F, 8.0F}}, {.rim = 1.5F}); });
        renderer.beginWorld(camera, {.ambientLight = math::Color(0.5F, 0.5F, 0.5F, 1.0F)});
        record(errors, [&renderer] { renderer.drawGlass({.bounds = {0.0F, 0.0F, 8.0F, 8.0F}}, {}); });
    });
    // clang-format on
    ASSERT_EQ(errors.size(), 5U);
    EXPECT_EQ(errors[0], "A glass shows the image behind it, so its shape takes no texture.");
    EXPECT_EQ(errors[1], "A glass needs corner radii, a border width and a softness of zero or more.");
    EXPECT_EQ(errors[2], "A glass needs a blur, a saturation, a brightness, a rim width and a refraction of zero or more.");
    EXPECT_EQ(errors[3], "A glass needs a rim from 0 to 1.");
    EXPECT_EQ(errors[4], "A glass draws in a canvas without ambient light. Draw it in a canvas that begins after the lit one.");
}

// A progressive blur shrinks and blurs each of its sizes once, gathers them in one image and mixes them over the glass, so a glass of two sizes takes six passes. A map whose radii are all zero copies what lies behind it in one pass, as a glass without a blur does.
TEST_F(Glass2DTest, BlursProgressivelyThroughOneImageOfItsSizes) {
    const graphics::RenderTarget target = fixture.engine().getGraphics().createRenderTarget(256, 256);
    // clang-format off
    const auto draw = [&](std::array<BlurMap2D::Stop, 2> stops, BlurMap2D::Edge edge) {
        BlurMap2D map{.edge = edge};
        map.setStops(stops);
        return test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
            Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
            renderer.beginTarget(target, topLeft(), {.clear = math::Color::black()});
            renderer.drawCircle({128.0F, 128.0F}, 60.0F, math::Color::white());
            renderer.drawGlass({.bounds = {32.0F, 96.0F, 192.0F, 64.0F}}, {.blur = 0.0F, .blurMap = map});
        }).passes;
    };
    // clang-format on

    const std::size_t sharp = draw({{{0.0F, 0.0F}, {1.0F, 0.0F}}}, BlurMap2D::Edge::Unbounded);
    const std::size_t blurred = draw({{{0.0F, 0.0F}, {1.0F, 6.0F}}}, BlurMap2D::Edge::Unbounded);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(BlurPyramid2D::getLevelCount(256, 256, 6.0F), 2U);
    EXPECT_EQ(blurred, sharp + 5);
    EXPECT_EQ(draw({{{0.0F, 0.0F}, {1.0F, 6.0F}}}, BlurMap2D::Edge::Bounded), blurred);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(Glass2DTest, DrawsTheSameGlassEveryFrameWithoutAllocating) {
    const graphics::RenderTarget target = fixture.engine().getGraphics().createRenderTarget(256, 256);
    BlurMap2D map{.kind = BlurMap2D::Kind::Radial, .edge = BlurMap2D::Edge::Bounded};
    map.setStops(std::array{BlurMap2D::Stop{0.0F, 0.0F}, BlurMap2D::Stop{1.0F, 30.0F}});
    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginTarget(target, topLeft(), {.clear = math::Color::black()});
        renderer.drawRect({0.0F, 0.0F, 128.0F, 256.0F}, math::Color::white());
        renderer.drawGlass({.bounds = {64.0F, 64.0F, 128.0F, 128.0F}, .rotation = 0.3F}, {.blur = 40.0F, .refraction = 6.0F});
        renderer.beginWorld(camera);
        renderer.drawRect({-200.0F, -200.0F, 400.0F, 400.0F}, math::Color::white());
        renderer.beginScreen();
        renderer.pushFade({0.0F, 0.0F, 600.0F, 300.0F}, {.length = 40.0F, .bottom = 1.0F});
        renderer.drawGlass({.kind = Shape2D::Kind::Ellipse, .bounds = {100.0F, 100.0F, 400.0F, 120.0F}}, {.blur = 24.0F, .tint = math::Color(1.0F, 1.0F, 1.0F, 0.3F)});
        renderer.drawGlass({.bounds = {100.0F, 300.0F, 400.0F, 120.0F}}, {.blur = 0.0F});
        renderer.drawGlass({.bounds = {100.0F, 440.0F, 400.0F, 120.0F}}, {.blur = 4.0F, .blurMap = map});
        renderer.popFade();
    }));
    // clang-format on
    fixture.frames(3);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    const test::AllocationTracker tracker;
    fixture.frames(5);
    EXPECT_EQ(tracker.getTotal(), 0U);
}

} // namespace haylen::graphics2d
