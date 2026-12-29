#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <initializer_list>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/2d/graphics/BlurMap2D.hpp"
#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Filter2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Gradient.hpp"
#include "haylen/graphics/RenderGraph.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "runtime/headless/Device.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"

namespace haylen::graphics2d {

class Group2DTest : public ::testing::Test {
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

    // Returns the stats of a frame that draws two overlapping squares inside a group with the options.
    [[nodiscard]] Renderer2D::Stats renderGroup(const Renderer2D::GroupOptions& options, const Renderer2D::CanvasOptions& canvas = {}) {
        // clang-format off
        return test::FrameRenderer::renderOnce(fixture, [this, options, canvas](core::Engine& engine) {
            Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
            renderer.beginWorld(camera, canvas);
            renderer.drawRect({-60.0F, -60.0F, 120.0F, 120.0F}, math::Color::white());
            renderer.beginGroup(options);
            renderer.drawRect({-20.0F, -20.0F, 40.0F, 40.0F}, math::Color(0.9F, 0.3F, 0.1F, 1.0F));
            renderer.drawRect({0.0F, 0.0F, 40.0F, 40.0F}, math::Color(0.1F, 0.3F, 0.9F, 1.0F));
            renderer.endGroup();
        });
        // clang-format on
    }

    [[nodiscard]] static Filter2D makeFilter(std::initializer_list<Filter2D::Function> functions) {
        return Filter2D::fold(std::span<const Filter2D::Function>(functions.begin(), functions.size()));
    }

    [[nodiscard]] static Filter2D::Function makeShadow(math::Vec2 offset, float blur) {
        Filter2D::Function shadow{.kind = Filter2D::Kind::DropShadow};
        shadow.shadow = {.offset = offset, .blur = blur, .color = math::Color(0.0F, 0.0F, 0.0F, 0.5F)};
        return shadow;
    }

    [[nodiscard]] static graphics::Gradient makeFade() {
        return graphics::Gradient({{.offset = 0.0F, .color = math::Color::white()}, {.offset = 1.0F, .color = math::Color::transparent()}});
    }

    test::EngineFixture fixture;
    Camera2D camera;
};

TEST_F(Group2DTest, RendersGroupsApartAndDrawsThemAsOneImage) {
    std::size_t visited = 0;
    // clang-format off
    const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        text::Font& font = *engine.getService<text::FontLibrary>().getDefaultFont();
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

TEST_F(Group2DTest, NestsGroupsAndMasksWithEveryKindOfDraw) {
    const std::array<math::Vec2, 3> points{{{0.0F, 0.0F}, {8.0F, 0.0F}, {4.0F, 6.0F}}};
    // clang-format off
    const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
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
TEST_F(Group2DTest, DrawsTheCanvasOfAMaskOnTheScreen) {
    // clang-format off
    test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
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

    const gpu::NullDevice::FrameRecord& frame = fixture.device().getGpu().getLastFrame();
    ASSERT_EQ(frame.passes.size(), 2U);
    EXPECT_FALSE(frame.passes[0].swapchain);
    EXPECT_EQ(frame.passes[0].draws, 2);
    EXPECT_TRUE(frame.passes[1].swapchain);
    EXPECT_EQ(frame.passes[1].draws, 3);
}

// Masks as small as the stones of a floor share images no larger than what they show, so they all cost one pass beside the pass of the canvas.
TEST_F(Group2DTest, DrawsSmallMasksSideBySideInOnePass) {
    // clang-format off
    const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginWorld(camera);
        for (int index = 0; index < 40; ++index) {
            const math::Vec2 place{static_cast<float>(index % 8) * 40.0F - 160.0F, static_cast<float>(index / 8) * 40.0F - 100.0F};
            renderer.pushMask({});
            renderer.drawCircle(place, 12.0F, math::Color::white());
            renderer.endMaskShape();
            renderer.drawRect({-400.0F, -300.0F, 800.0F, 600.0F}, math::Color::white());
            renderer.popMask();
        }
    });
    // clang-format on
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(stats.passes, 1U);

    const graphics::RenderGraph::Description graph = fixture.engine().getFrameComposer().getRenderGraph().getDescription();
    // clang-format off
    const auto shared = std::ranges::find_if(graph.images, [](const graphics::RenderGraph::Description::ImageInfo& image) {
        return !image.imported;
    });
    // clang-format on
    ASSERT_NE(shared, graph.images.end());
    const math::Vec2 screen = fixture.engine().getService<graphics::Viewport>().getFramebufferSize();
    EXPECT_LT(static_cast<float>(shared->desc.width * shared->desc.height), screen.x * screen.y * 0.25F);
}

// A mask whose content lies past its shape or its clip, and a group without draws, show nothing, so they cost no pass and no draw.
TEST_F(Group2DTest, SkipsTheGroupsThatShowNothing) {
    // clang-format off
    static_cast<void>(test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginWorld(camera);
        renderer.pushMask({});
        renderer.drawCircle({-60.0F, 0.0F}, 20.0F, math::Color::white());
        renderer.endMaskShape();
        renderer.drawRect({20.0F, -20.0F, 40.0F, 40.0F}, math::Color::white());
        renderer.popMask();
        renderer.beginGroup({});
        renderer.endGroup();
        renderer.pushClip({-60.0F, -60.0F, 40.0F, 40.0F});
        renderer.beginGroup({});
        renderer.drawRect({20.0F, -20.0F, 40.0F, 40.0F}, math::Color::white());
        renderer.endGroup();
        renderer.popClip();
    }));
    // clang-format on
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    const gpu::NullDevice::FrameRecord& frame = fixture.device().getGpu().getLastFrame();
    ASSERT_EQ(frame.passes.size(), 1U);
    EXPECT_EQ(frame.passes[0].draws, 0);
}

// A card with a blur and a drop shadow takes images of what it holds and not of the screen, the same ones in every frame while it moves, and nothing at all once it scrolled out of its clip with everything that its shadow and its content reach.
TEST_F(Group2DTest, BlursACardThatMovesInImagesOfItsSize) {
    const Renderer2D::GroupOptions options{.filter = makeFilter({{.kind = Filter2D::Kind::Blur, .amount = 2.0F}, makeShadow({0.0F, 6.0F}, 6.0F)})};
    math::Vec2 place;
    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this, &options, &place](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginWorld(camera);
        renderer.pushClip({-150.0F, -100.0F, 300.0F, 200.0F});
        renderer.beginGroup(options);
        renderer.drawRect({place.x - 20.0F, place.y - 20.0F, 40.0F, 40.0F}, math::Color::white());
        renderer.beginGroup({.opacity = 0.5F});
        renderer.drawCircle(place, 10.0F, math::Color::white());
        renderer.endGroup();
        renderer.endGroup();
        renderer.popClip();
    }));
    // clang-format on
    fixture.frames(3);

    const math::Vec2 screen = fixture.engine().getService<graphics::Viewport>().getFramebufferSize();
    // clang-format off
    const auto getHeldPixels = [this] {
        float pixels = 0.0F;
        for (const graphics::RenderGraph::Description::ImageInfo& image : fixture.engine().getFrameComposer().getRenderGraph().getDescription().images) {
            pixels += image.imported ? 0.0F : static_cast<float>(image.desc.width * image.desc.height);
        }

        return pixels;
    };
    // clang-format on
    EXPECT_GT(getHeldPixels(), 0.0F);
    EXPECT_LT(getHeldPixels(), screen.x * screen.y);

    const std::size_t images = fixture.device().getGpu().getImageCount();
    for (int step = 0; step < 40; ++step) {
        place += math::Vec2{1.3F, 0.7F};
        fixture.frames(1);
    }

    EXPECT_EQ(fixture.device().getGpu().getImageCount(), images);

    place = {900.0F, 0.0F};
    fixture.frames(1);
    EXPECT_EQ(fixture.device().getGpu().getLastFrame().passes.size(), 1U);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A group that a hover fades in and out takes back the image it left in the frames before, and the spare image goes back to the device once it waited longer than its age.
TEST_F(Group2DTest, KeepsTheImageOfAGroupThatComesBackInTheNextFrames) {
    gpu::NullDevice& gpu = fixture.device().getGpu();
    // clang-format off
    const auto drawPlain = [this](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginWorld(camera);
        renderer.drawRect({-60.0F, -60.0F, 120.0F, 120.0F}, math::Color::white());
    };
    // clang-format on

    static_cast<void>(renderGroup({.opacity = 0.5F}));
    const std::size_t withGroup = gpu.getImageCount();
    static_cast<void>(test::FrameRenderer::renderOnce(fixture, drawPlain));
    EXPECT_EQ(gpu.getImageCount(), withGroup);
    static_cast<void>(renderGroup({.opacity = 0.5F}));
    EXPECT_EQ(gpu.getImageCount(), withGroup);
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    static_cast<void>(test::FrameRenderer::renderOnce(fixture, drawPlain));
    fixture.frames(static_cast<int>(graphics::RenderGraph::kSpareFrames) + 2);
    EXPECT_LT(gpu.getImageCount(), withGroup);
}

TEST_F(Group2DTest, ClosesWhatACanvasLeavesOpen) {
    // clang-format off
    const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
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

TEST_F(Group2DTest, RejectsCallsThatMatchNothing) {
    std::vector<std::string> errors;
    // clang-format off
    test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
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
    EXPECT_EQ(errors[2], "The \"popMask\" call has no matching \"pushMask\".");
    EXPECT_EQ(errors[3], "The \"endMaskShape\" call has no matching \"pushMask\".");
    EXPECT_EQ(errors[4], "A group needs an opacity from 0 to 1.");
    EXPECT_EQ(errors[5], "A group needs a dither of zero or more.");
    EXPECT_EQ(errors[6], "A mask needs a dither of zero or more.");
    EXPECT_EQ(errors[7], errors[2]);
    EXPECT_EQ(errors[8], errors[1]);
}

TEST_F(Group2DTest, BlendsAGroupWithACopyOfWhatLiesBelowIt) {
    // clang-format off
    const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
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

// Groups that mix with what lies below share one copy of it until one of them reaches pixels that a draw since the copy changed.
TEST_F(Group2DTest, SharesTheCopyOfWhatLiesBelowGroupsThatLieApart) {
    // clang-format off
    const auto countPasses = [this](float step) {
        const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [this, step](core::Engine& engine) {
            Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
            renderer.beginWorld(camera);
            renderer.drawRect({-100.0F, -100.0F, 200.0F, 200.0F}, math::Color::white());
            for (int index = 0; index < 4; ++index) {
                renderer.beginGroup({.order = {.blend = graphics::BlendMode::Type::Overlay}});
                renderer.drawRect({static_cast<float>(index) * step - 80.0F, 0.0F, 30.0F, 30.0F}, math::Color(0.2F, 0.4F, 0.8F, 1.0F));
                renderer.endGroup();
            }
        });
        return stats.passes;
    };
    // clang-format on

    // The images of the groups, the canvas up to the first copy, the copy and the canvas with the groups, and one copy and one more pass of the canvas for each group that lies over the one before it.
    EXPECT_EQ(countPasses(40.0F), 4U);
    EXPECT_EQ(countPasses(20.0F), 10U);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A group that holds one that mixes with what lies below it copies its own small image, so a tile with a blend inside round corners never costs an image of the whole screen.
TEST_F(Group2DTest, MixesInsideAGroupInImagesOfItsSize) {
    // clang-format off
    const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [this](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginWorld(camera);
        renderer.beginGroup({.opacity = 0.9F});
        renderer.drawRect({-20.0F, -20.0F, 40.0F, 40.0F}, math::Color(0.9F, 0.3F, 0.1F, 1.0F));
        renderer.beginGroup({.order = {.blend = graphics::BlendMode::Type::Overlay}});
        renderer.drawRect({-10.0F, -10.0F, 40.0F, 40.0F}, math::Color(0.1F, 0.3F, 0.9F, 1.0F));
        renderer.endGroup();
        renderer.endGroup();
    });
    // clang-format on
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    // The inner group, the outer one up to it, the copy and the outer one with it, before the pass of the screen that the composer opens.
    EXPECT_EQ(stats.passes, 4U);
    const math::Vec2 screen = fixture.engine().getService<graphics::Viewport>().getFramebufferSize();
    for (const graphics::RenderGraph::Description::ImageInfo& image : fixture.engine().getFrameComposer().getRenderGraph().getDescription().images) {
        if (!image.imported) {
            EXPECT_LT(static_cast<float>(image.desc.width * image.desc.height), screen.x * screen.y * 0.25F) << image.name;
        }
    }
}

TEST_F(Group2DTest, KeepsTheModesThatReadWhatLiesBelowForGroups) {
    std::vector<std::string> errors;
    // clang-format off
    test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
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
TEST_F(Group2DTest, DropsAFrameWhoseGroupsCannotCloseAtItsEnd) {
    // clang-format off
    test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginWorld(camera, {.ambientLight = math::Color(0.5F, 0.5F, 0.5F, 1.0F)});
        renderer.beginGroup({.order = {.blend = graphics::BlendMode::Type::SoftLight}});
        renderer.drawRect({0.0F, 0.0F, 8.0F, 8.0F}, math::Color::white());
    });
    // clang-format on
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_THROW(static_cast<void>(fixture.engine().getService<haylen::graphics2d::Renderer2D>().isCanvasLit()), std::logic_error);
}

// The colors of a filter grade the image of the group as it composites, in a variant of the program that only groups with colors take, so they cost no pass and no draw.
TEST_F(Group2DTest, GradesTheColorsOfAGroupAsItComposites) {
    const Renderer2D::Stats plain = renderGroup({});
    const Renderer2D::Stats graded = renderGroup({.filter = makeFilter({{.kind = Filter2D::Kind::Sepia, .amount = 1.0F}, {.kind = Filter2D::Kind::Contrast, .amount = 1.5F}})});
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(graded.passes, plain.passes);
    EXPECT_EQ(graded.drawCalls, plain.drawCalls);

    // A group of a lit canvas and one that blends with what lies below grade their images in variants of their own.
    static_cast<void>(renderGroup({.filter = makeFilter({{.kind = Filter2D::Kind::Sepia, .amount = 1.0F}})}, {.ambientLight = math::Color(0.5F, 0.5F, 0.5F, 1.0F)}));
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    static_cast<void>(renderGroup({.order = {.layer = 1, .blend = graphics::BlendMode::Type::Overlay}, .filter = makeFilter({{.kind = Filter2D::Kind::Invert, .amount = 1.0F}})}));
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A blur and a drop shadow blur the image of the group through images of their own, and the shadow draws once more under the group.
TEST_F(Group2DTest, BlursAGroupAndCastsItsShadowUnderIt) {
    const Renderer2D::Stats plain = renderGroup({});
    const Renderer2D::Stats blurred = renderGroup({.filter = makeFilter({{.kind = Filter2D::Kind::Blur, .amount = 6.0F}})});
    const Renderer2D::Stats shadowed = renderGroup({.filter = makeFilter({makeShadow({4.0F, 6.0F}, 0.0F)})});
    const Renderer2D::Stats both = renderGroup({.filter = makeFilter({{.kind = Filter2D::Kind::Blur, .amount = 6.0F}, makeShadow({4.0F, 6.0F}, 10.0F)})});
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    EXPECT_GT(blurred.passes, plain.passes);
    EXPECT_GT(blurred.drawCalls, plain.drawCalls);

    // A sharp shadow reads the image of the group as it is, so it adds a draw and no pass.
    EXPECT_EQ(shadowed.passes, plain.passes);
    EXPECT_EQ(shadowed.drawCalls, plain.drawCalls + 1U);

    // A blurred shadow blurs apart from the group, over a radius that holds the blur of the group too.
    EXPECT_GT(both.passes, blurred.passes);
    EXPECT_GT(both.drawCalls, blurred.drawCalls + 1U);
}

// A panel that grows from nothing holds groups whose blurs span no pixel in its first frame.
TEST_F(Group2DTest, DrawsABlurredGroupUnderATransformOfNoSize) {
    const Filter2D filter = makeFilter({{.kind = Filter2D::Kind::Blur, .amount = 6.0F}, makeShadow({4.0F, 6.0F}, 10.0F)});
    // clang-format off
    const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [this, &filter](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginWorld(camera);
        renderer.pushTransform(math::Transform2D::scaling({0.0F, 0.0F}));
        renderer.beginGroup({.filter = filter});
        renderer.drawRect({0.0F, 0.0F, 40.0F, 40.0F}, math::Color::white());
        renderer.endGroup();
        renderer.popTransform();
    });
    // clang-format on
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(stats.sprites, 0U);
}

// A progressive blur of a group blurs what the group drew through an image of its own, over the box of its draws or over the area of its map, and the shadow of the group blurs apart from it.
TEST_F(Group2DTest, BlursAGroupProgressively) {
    BlurMap2D map;
    map.setStops(std::array{BlurMap2D::Stop{0.0F, 0.0F}, BlurMap2D::Stop{1.0F, 12.0F}});
    const Filter2D::Function blur{.kind = Filter2D::Kind::Blur, .map = map};
    const Renderer2D::Stats plain = renderGroup({});
    const Renderer2D::Stats blurred = renderGroup({.filter = makeFilter({blur})});
    EXPECT_GT(blurred.passes, plain.passes);

    // Every pass clears what lies around the blur, so the group composites nothing that an earlier frame left there.
    for (const gpu::NullDevice::PassRecord& pass : fixture.device().getGpu().getLastFrame().passes) {
        EXPECT_TRUE(pass.swapchain || pass.load != gpu::Device::Load::Keep);
    }

    map.edge = BlurMap2D::Edge::Bounded;
    map.area = math::Rect2D{-20.0F, 0.0F, 60.0F, 20.0F};
    const Renderer2D::Stats bounded = renderGroup({.filter = makeFilter({{.kind = Filter2D::Kind::Blur, .map = map}})});
    EXPECT_EQ(bounded.passes, blurred.passes);

    const Renderer2D::Stats shadowed = renderGroup({.filter = makeFilter({blur, makeShadow({4.0F, 6.0F}, 10.0F)})});
    EXPECT_GT(shadowed.passes, blurred.passes);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The group composites the whole image of its blur and of the blur of its shadow, so the blurs, which draw only around the pixels of the group, clear the rest of every image instead of leaving what the GPU or an earlier frame left there.
TEST_F(Group2DTest, ClearsTheImagesOfItsBlursAroundWhatTheyBlur) {
    static_cast<void>(renderGroup({.filter = makeFilter({{.kind = Filter2D::Kind::Blur, .amount = 6.0F}, makeShadow({4.0F, 6.0F}, 10.0F)})}));
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    const gpu::NullDevice::FrameRecord& frame = fixture.device().getGpu().getLastFrame();
    std::size_t offscreen = 0;
    for (const gpu::NullDevice::PassRecord& pass : frame.passes) {
        if (!pass.swapchain) {
            EXPECT_EQ(pass.load, gpu::Device::Load::Clear);
            ++offscreen;
        }
    }

    // The image of the group and, for the blur and the shadow, at least the shrink to half the size and the blurs along each axis.
    EXPECT_GE(offscreen, 7U);
}

// A mask cuts the group by a gradient or a picture, through the shape of a mask that the group draws for it.
TEST_F(Group2DTest, MasksAGroupByAGradientOrAPicture) {
    const Renderer2D::Stats plain = renderGroup({});
    const Renderer2D::Stats masked = renderGroup({.mask = Renderer2D::GroupMask{.area = {-40.0F, -40.0F, 80.0F, 80.0F}, .gradient = makeFade()}});
    const Renderer2D::Stats blurred = renderGroup({.filter = makeFilter({{.kind = Filter2D::Kind::Blur, .amount = 4.0F}}), .mask = Renderer2D::GroupMask{.area = {-40.0F, -40.0F, 80.0F, 80.0F}, .gradient = makeFade(), .mode = Renderer2D::MaskMode::Outside}});
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    // The shape of the mask renders in a canvas of its own next to the content.
    EXPECT_EQ(masked.canvases, plain.canvases + 1U);

    // A blurred group cuts its content by the mask before it blurs, so the mask lies inside a group of its own.
    EXPECT_EQ(blurred.canvases, masked.canvases + 1U);

    std::vector<std::string> errors;
    // clang-format off
    test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginWorld(camera);
        record(errors, [&renderer] { renderer.beginGroup({.mask = Renderer2D::GroupMask{.area = {0.0F, 0.0F, 10.0F, 10.0F}}}); });
        renderer.beginGroup({.mask = Renderer2D::GroupMask{.area = {0.0F, 0.0F, 10.0F, 10.0F}, .gradient = makeFade()}});
        record(errors, [&renderer] { renderer.popMask(); });
        renderer.endGroup();
    });
    // clang-format on
    ASSERT_EQ(errors.size(), 2U);
    EXPECT_EQ(errors[0], "The mask of a group needs a gradient or an image, and only one of them.");
    EXPECT_EQ(errors[1], "The \"popMask\" call has no matching \"pushMask\".");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A mask that no draw shows, such as a cube, is refused, and the draws that follow lie in no group.
TEST_F(Group2DTest, LeavesNoGroupOpenAfterAMaskItCannotDraw) {
    const graphics::Texture cube = fixture.engine().getGraphics().createTexture(graphics::Device::TextureData{.type = gpu::Device::TextureType::Cube, .width = 4, .height = 4, .layers = 6}, math::Color::white());
    const Renderer2D::GroupMask mask{.area = {0.0F, 0.0F, 10.0F, 10.0F}, .image = cube};
    std::vector<std::string> errors;
    std::vector<std::size_t> open;
    // clang-format off
    test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginWorld(camera);
        record(errors, [&renderer, &mask] { renderer.beginGroup({.mask = mask}); });
        open.push_back(renderer.getOpenGroupCount());
        record(errors, [&renderer, &mask] { renderer.beginGroup({.filter = makeFilter({{.kind = Filter2D::Kind::Blur, .amount = 4.0F}}), .mask = mask}); });
        open.push_back(renderer.getOpenGroupCount());
    });
    // clang-format on
    ASSERT_EQ(errors.size(), 2U);
    EXPECT_NE(errors[0].find("A texture of the kind \"cube\" is no image that a draw shows."), std::string::npos) << errors[0];
    EXPECT_EQ(errors[1], errors[0]);
    EXPECT_EQ(open, (std::vector<std::size_t>{0U, 0U}));
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A group keeps its images and the images of its blurs, so a frame that draws a blurred, shadowed and masked group again allocates nothing, and neither does one that blurs progressively.
TEST_F(Group2DTest, DrawsABlurredGroupEveryFrameWithoutAllocating) {
    BlurMap2D map;
    map.setStops(std::array{BlurMap2D::Stop{0.0F, 0.0F}, BlurMap2D::Stop{1.0F, 20.0F}});
    const Renderer2D::GroupOptions progressive{.filter = makeFilter({{.kind = Filter2D::Kind::Blur, .map = map}})};
    const Renderer2D::GroupOptions options{
        .opacity = 0.8F,
        .filter = makeFilter({{.kind = Filter2D::Kind::Saturate, .amount = 0.4F}, {.kind = Filter2D::Kind::Blur, .amount = 8.0F}, makeShadow({0.0F, 6.0F}, 12.0F)}),
        .mask = Renderer2D::GroupMask{.area = {-60.0F, -60.0F, 120.0F, 120.0F}, .gradient = makeFade()},
    };
    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this, &options, &progressive](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginWorld(camera);
        renderer.drawRect({-80.0F, -80.0F, 160.0F, 160.0F}, math::Color::white());
        renderer.beginGroup(options);
        renderer.drawRect({-20.0F, -20.0F, 40.0F, 40.0F}, math::Color(0.9F, 0.3F, 0.1F, 1.0F));
        renderer.drawCircle({10.0F, 10.0F}, 24.0F, math::Color(0.1F, 0.3F, 0.9F, 1.0F));
        renderer.endGroup();
        renderer.beginGroup(progressive);
        renderer.drawCircle({40.0F, 10.0F}, 24.0F, math::Color(0.1F, 0.3F, 0.9F, 1.0F));
        renderer.endGroup();
    }));
    // clang-format on
    fixture.frames(3);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    const test::AllocationTracker tracker;
    fixture.frames(5);
    EXPECT_EQ(tracker.getTotal(), 0U);
}

TEST_F(Group2DTest, DrawsTheSameGroupsEveryFrameWithoutAllocating) {
    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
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
