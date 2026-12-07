#include <gtest/gtest.h>

#include <array>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/2d/graphics/Camera.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/plugins/Graphics2DPlugin.hpp"
#include "haylen/text/Font.hpp"
#include "platform/headless/HeadlessHost.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"

namespace haylen::graphics2d {

class GroupTest : public ::testing::Test {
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

    test::EngineFixture fixture;
    Camera camera;
};

TEST_F(GroupTest, RendersGroupsApartAndDrawsThemAsOneImage) {
    std::size_t visited = 0;
    // clang-format off
    const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::plugins::Graphics2DPlugin>().getRenderer();
        text::Font& font = *engine.getDefaultFont();
        renderer.beginWorld(camera);
        renderer.drawText(font, "Before", {0.0F, 0.0F});
        renderer.pushClip({-50.0F, -50.0F, 100.0F, 100.0F});
        renderer.beginGroup({.opacity = 0.5F, .order = {.layer = 2}});
        renderer.drawText(font, "Inside", {0.0F, 20.0F});
        renderer.drawText(font, "Inside", {0.0F, 40.0F});
        renderer.endGroup();
        renderer.popClip();
        renderer.drawText(font, "After", {0.0F, 60.0F});
        visited = 0;
        renderer.visitDrawn([&visited](const Renderer2D::Drawn&) { ++visited; });
    });
    // clang-format on
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    // The canvas keeps only its own draws around the image of the group, which renders in a pass of its own.
    EXPECT_EQ(visited, 2U);
    EXPECT_EQ(stats.canvases, 2U);
    EXPECT_EQ(stats.passes, 1U);
}

TEST_F(GroupTest, NestsGroupsAndMasksWithEveryKindOfDraw) {
    const std::array<math::Vec2, 3> points{{{0.0F, 0.0F}, {8.0F, 0.0F}, {4.0F, 6.0F}}};
    // clang-format off
    const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::plugins::Graphics2DPlugin>().getRenderer();
        renderer.beginWorld(camera);
        renderer.drawMetaballs(points, 4.0F);
        renderer.pushMask({.mode = Renderer2D::MaskMode::Outside, .order = {.layer = 1}});
        renderer.drawCircle({0.0F, 0.0F}, 30.0F, math::Color::white());
        renderer.endMaskShape();
        renderer.beginGroup({.opacity = 0.25F});
        renderer.drawMetaballs(points, 6.0F);
        renderer.drawStroke(points, {.width = 3.0F});
        renderer.endGroup();
        renderer.drawRect({0.0F, 0.0F, 50.0F, 50.0F}, math::Color::white());
        renderer.popMask();
        renderer.drawMetaballs(points, 2.0F);
        renderer.beginScreen();
        renderer.drawRect({0.0F, 0.0F, 5.0F, 5.0F}, math::Color::white());
    });
    // clang-format on
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    // The world canvas, the shape and the content of the mask, the group inside the content and the screen canvas.
    EXPECT_EQ(stats.canvases, 5U);
}

// A mask of a world canvas renders its shape and its content first, and the screen draws the canvas with its own draws around the image of the mask.
TEST_F(GroupTest, DrawsTheCanvasOfAMaskOnTheScreen) {
    // clang-format off
    test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::plugins::Graphics2DPlugin>().getRenderer();
        renderer.beginWorld(camera);
        renderer.drawRect({-50.0F, -50.0F, 100.0F, 100.0F}, math::Color::fromHex(0x0000FFFFU));
        renderer.pushMask({});
        renderer.drawCircle({0.0F, 0.0F}, 30.0F, math::Color::white());
        renderer.endMaskShape();
        renderer.drawRect({-50.0F, -50.0F, 100.0F, 100.0F}, math::Color::fromHex(0x00FF00FFU));
        renderer.popMask();
        renderer.drawRect({-10.0F, -10.0F, 20.0F, 20.0F}, math::Color::fromHex(0xFF0000FFU));
    });
    // clang-format on
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    const gpu::NullDevice::FrameRecord& frame = fixture.host().getGpu().getLastFrame();
    ASSERT_EQ(frame.passes.size(), 3U);
    EXPECT_FALSE(frame.passes[0].swapchain);
    EXPECT_EQ(frame.passes[0].draws, 1);
    EXPECT_FALSE(frame.passes[1].swapchain);
    EXPECT_EQ(frame.passes[1].draws, 1);
    EXPECT_TRUE(frame.passes[2].swapchain);
    EXPECT_EQ(frame.passes[2].draws, 3);
}

TEST_F(GroupTest, ClosesWhatACanvasLeavesOpen) {
    // clang-format off
    const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::plugins::Graphics2DPlugin>().getRenderer();
        renderer.beginWorld(camera);
        renderer.beginGroup({});
        renderer.pushMask({});
        renderer.drawRect({0.0F, 0.0F, 5.0F, 5.0F}, math::Color::white());
        renderer.beginScreen();
        renderer.beginGroup({});
        renderer.pushMask({});
        renderer.endMaskShape();
    });
    // clang-format on
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(stats.canvases, 8U);
}

TEST_F(GroupTest, RejectsCallsThatMatchNothing) {
    std::vector<std::string> errors;
    // clang-format off
    test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::plugins::Graphics2DPlugin>().getRenderer();
        record(errors, [&renderer] { renderer.beginGroup({}); });
        renderer.beginWorld(camera);
        record(errors, [&renderer] { renderer.endGroup(); });
        record(errors, [&renderer] { renderer.popMask(); });
        record(errors, [&renderer] { renderer.endMaskShape(); });
        record(errors, [&renderer] { renderer.beginGroup({.opacity = 2.0F}); });
        record(errors, [&renderer] { renderer.beginGroup({.dither = -1.0F}); });
        record(errors, [&renderer] { renderer.pushMask({.dither = -1.0F}); });
        renderer.pushMask({});
        record(errors, [&renderer] { renderer.popMask(); });
        record(errors, [&renderer] { renderer.endGroup(); });
    });
    // clang-format on
    ASSERT_EQ(errors.size(), 9U);
    EXPECT_NE(errors[0].find("No canvas is active."), std::string::npos);
    EXPECT_EQ(errors[1], "The \"endGroup\" call has no matching \"beginGroup\".");
    EXPECT_EQ(errors[2], "The \"popMask\" call has no matching \"pushMask\" whose shape ended with \"endMaskShape\".");
    EXPECT_EQ(errors[3], "The \"endMaskShape\" call has no matching \"pushMask\".");
    EXPECT_EQ(errors[4], "A group needs an opacity from 0 to 1.");
    EXPECT_EQ(errors[5], "A group needs a dither of zero or more.");
    EXPECT_EQ(errors[6], "A mask needs a dither of zero or more.");
    EXPECT_EQ(errors[7], errors[2]);
    EXPECT_EQ(errors[8], errors[1]);
}

TEST_F(GroupTest, BlendsAGroupWithACopyOfWhatLiesBelowIt) {
    // clang-format off
    const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::plugins::Graphics2DPlugin>().getRenderer();
        renderer.beginWorld(camera);
        renderer.drawRect({0.0F, 0.0F, 80.0F, 80.0F}, math::Color::white());
        renderer.beginGroup({.order = {.layer = 1, .blend = graphics::BlendMode::Type::Overlay}});
        renderer.drawRect({20.0F, 20.0F, 80.0F, 80.0F}, math::Color(0.2F, 0.4F, 0.8F, 1.0F));
        renderer.endGroup();
        renderer.drawRect({60.0F, 60.0F, 20.0F, 20.0F}, math::Color::white(), {.layer = 2});
    });
    // clang-format on
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    // The group renders, the canvas draws offscreen up to the group, copies what it drew and goes on in a pass that keeps it, before it reaches the pass of the screen that the composer opens.
    EXPECT_EQ(stats.passes, 4U);
}

TEST_F(GroupTest, KeepsTheModesThatReadWhatLiesBelowForGroups) {
    std::vector<std::string> errors;
    // clang-format off
    test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::plugins::Graphics2DPlugin>().getRenderer();
        renderer.beginWorld(camera, {.ambientLight = math::Color(0.5F, 0.5F, 0.5F, 1.0F)});
        record(errors, [&renderer] { renderer.drawRect({0.0F, 0.0F, 8.0F, 8.0F}, math::Color::white(), {.blend = graphics::BlendMode::Type::Difference}); });
        renderer.beginGroup({.order = {.blend = graphics::BlendMode::Type::SoftLight}});
        renderer.drawRect({0.0F, 0.0F, 8.0F, 8.0F}, math::Color::white());
        record(errors, [&renderer] { renderer.endGroup(); });
    });
    // clang-format on
    ASSERT_EQ(errors.size(), 2U);
    EXPECT_EQ(errors[0], "The blend mode \"difference\" mixes with what lies below, which only groups do. Draw inside \"beginGroup\" with that blend instead.");
    EXPECT_EQ(errors[1], "A group that blends with what lies below draws in a canvas without ambient light.");
}

// A group that cannot close when its frame ends fails that frame alone, and the next frame draws none of what the failed one drew.
TEST_F(GroupTest, DropsAFrameWhoseGroupsCannotCloseAtItsEnd) {
    // clang-format off
    test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::plugins::Graphics2DPlugin>().getRenderer();
        renderer.beginWorld(camera, {.ambientLight = math::Color(0.5F, 0.5F, 0.5F, 1.0F)});
        renderer.beginGroup({.order = {.blend = graphics::BlendMode::Type::SoftLight}});
        renderer.drawRect({0.0F, 0.0F, 8.0F, 8.0F}, math::Color::white());
    });
    // clang-format on
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_THROW((void)fixture.engine().getService<haylen::plugins::Graphics2DPlugin>().getRenderer().isCanvasLit(), std::logic_error);
}

TEST_F(GroupTest, DrawsTheSameGroupsEveryFrameWithoutAllocating) {
    // clang-format off
    fixture.engine().getScenes().replace(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::plugins::Graphics2DPlugin>().getRenderer();
        renderer.beginWorld(camera);
        renderer.pushClip({0.0F, 0.0F, 100.0F, 100.0F});
        renderer.pushFade({0.0F, 0.0F, 100.0F, 100.0F}, {.length = 20.0F, .top = 1.0F, .right = 0.5F});
        renderer.pushMask({.mode = Renderer2D::MaskMode::Inside, .dither = 4.0F});
        renderer.drawCircle({0.0F, 0.0F}, 30.0F, math::Color::white());
        renderer.endMaskShape();
        renderer.beginGroup({.opacity = 0.5F, .dither = 2.0F});
        renderer.drawRect({0.0F, 0.0F, 50.0F, 50.0F}, math::Color::white());
        renderer.endGroup();
        renderer.popMask();
        renderer.popFade();
        renderer.popClip();
        renderer.beginGroup({.order = {.blend = graphics::BlendMode::Type::Multiply}});
        renderer.drawRect({10.0F, 10.0F, 50.0F, 50.0F}, math::Color::white());
        renderer.endGroup();
        renderer.pushFade({0.0F, 0.0F, 60.0F, 60.0F}, {.length = 10.0F, .left = 1.0F});
        renderer.beginGroup({.order = {.blend = graphics::BlendMode::Type::ColorBurn}});
        renderer.drawRect({10.0F, 10.0F, 50.0F, 50.0F}, math::Color::white());
        renderer.endGroup();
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
