#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <vector>

#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"

namespace haylen::graphics2d {

TEST(ScreenEffects2DTest, CameraFlashFadesOverWorldCanvases) {
    Camera2D camera;
    EXPECT_EQ(camera.getFlashColor().a, 0.0F);
    camera.flash(math::Color{1.0F, 1.0F, 1.0F, 0.8F}, 0.5F);
    EXPECT_FLOAT_EQ(camera.getFlashColor().a, 0.8F);
    camera.update(0.25F);
    EXPECT_FLOAT_EQ(camera.getFlashColor().a, 0.2F);
    camera.update(0.5F);
    EXPECT_EQ(camera.getFlashColor(), math::Color::transparent());

    test::EngineFixture fixture;
    const graphics::Texture texture = fixture.engine().getGraphics().createTexture(graphics::Image(4, 4, math::Color::white()));
    camera.flash(math::Color::white(), 1.0F);
    // clang-format off
    const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<Renderer2D>();
        renderer.beginWorld(camera);
        renderer.draw({.texture = texture});
        renderer.beginWorld(Camera2D{});
        renderer.draw({.texture = texture});
    });
    // clang-format on
    EXPECT_EQ(stats.sprites, 3U);
}

TEST(ScreenEffects2DTest, DistortionDrawsGoIntoTheMapOfCompositedCanvases) {
    test::EngineFixture fixture;
    const graphics::Texture texture = fixture.engine().getGraphics().createTexture(graphics::Image(4, 4, math::Color::white()));
    const DrawOrder2D bending{.distortion = 0.5F};

    // A plain canvas has no distortion map and skips the draws, and a composited one renders them in a pass of their own.
    // clang-format off
    const Renderer2D::Stats plain = test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<Renderer2D>();
        renderer.beginWorld(Camera2D{});
        renderer.draw({.texture = texture, .order = bending});
        renderer.drawCircle({}, 20.0F, math::Color::white(), bending);
    });
    std::size_t visible = 0;
    const Renderer2D::Stats bent = test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<Renderer2D>();
        renderer.beginWorld(Camera2D{}, {.postProcess = PostProcess2D{.distortion = 32.0F}});
        renderer.draw({.texture = texture});
        renderer.draw({.texture = texture, .order = bending});
        renderer.drawBatch(texture, std::vector<SpriteInstance2D>(3, SpriteInstance2D{.size = {8.0F, 8.0F}}), {.order = bending});
        renderer.drawCircle({}, 20.0F, math::Color::white(), bending);
        renderer.visitDrawn([&](const Renderer2D::Drawn&) { ++visible; });
    });
    const Renderer2D::Stats flat = test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<Renderer2D>();
        renderer.beginWorld(Camera2D{}, {.postProcess = PostProcess2D{.distortion = 32.0F}});
        renderer.draw({.texture = texture});
    });
    // clang-format on
    EXPECT_EQ(plain.sprites, 0U);
    EXPECT_EQ(plain.vertices, 0U);
    EXPECT_EQ(bent.sprites, 5U);
    EXPECT_EQ(visible, 1U);

    // The distortion draws take a pass of their own, and the map blurs by a deviation that grows with the bend distance, through smaller sizes for a longer bend, so the bend never folds the image.
    EXPECT_GT(bent.passes, flat.passes + 3U);
    // clang-format off
    const auto bend = [&](float distance) {
        return test::FrameRenderer::renderOnce(fixture, [&, distance](core::Engine& engine) {
            Renderer2D& renderer = engine.getService<Renderer2D>();
            renderer.beginWorld(Camera2D{}, {.postProcess = PostProcess2D{.distortion = distance}});
            renderer.draw({.texture = texture, .order = bending});
        }).passes;
    };
    // clang-format on
    EXPECT_GT(bend(64.0F), bend(4.0F));

    Renderer2D& renderer = fixture.engine().getService<Renderer2D>();
    renderer.beginWorld(Camera2D{}, {.ambientLight = math::Color::white()});
    const StaticSpriteBatch2D baked = renderer.createStaticBatch(texture, std::vector<SpriteInstance2D>(1, SpriteInstance2D{.size = {4.0F, 4.0F}}));
    EXPECT_THROW(renderer.drawStatic(baked, {.order = bending}), std::invalid_argument);
    EXPECT_THROW(renderer.drawText(*fixture.engine().getService<text::FontLibrary>().getDefaultFont(), "Bent", {}, {}, bending), std::invalid_argument);
    fixture.frames(1);
}

TEST(ScreenEffects2DTest, BloomAndBlurAddPassesAtHalfTheSize) {
    test::EngineFixture fixture;
    const graphics::Texture texture = fixture.engine().getGraphics().createTexture(graphics::Image(4, 4, math::Color::white()));
    // clang-format off
    const auto render = [&](const PostProcess2D& post) {
        return test::FrameRenderer::renderOnce(fixture, [&, post](core::Engine& engine) {
            Renderer2D& renderer = engine.getService<Renderer2D>();
            renderer.beginWorld(Camera2D{}, {.postProcess = post});
            renderer.draw({.texture = texture});
        });
    };
    // clang-format on
    const Renderer2D::Stats plain = render({});
    const Renderer2D::Stats lens = render({.chromaticAberration = 4.0F, .pixelate = 6.0F});
    const Renderer2D::Stats bloom = render({.bloomStrength = 0.8F, .bloomRadius = 4.0F});
    const Renderer2D::Stats both = render({.blur = 4.0F, .bloomStrength = 0.8F, .bloomRadius = 4.0F});

    // The lens effects live in the composite, and a narrow bloom or blur shrinks once and blurs twice after the first stage.
    EXPECT_EQ(lens.passes, plain.passes);
    EXPECT_EQ(render({.grain = 0.3F, .dither = true}).passes, plain.passes);
    EXPECT_EQ(bloom.passes, plain.passes + 4U);
    EXPECT_EQ(both.passes, plain.passes + 7U);
    EXPECT_EQ(both.drawCalls, plain.drawCalls + 7U);

    // A radius that spans more than four texels of the half-size image shrinks on to a smaller size and grows back for every halving it needs, so its taps never lie more than a texel apart.
    const float halfTexelsPerUnit = std::floor(fixture.device().getFramebufferSize().x * 0.5F) / fixture.engine().getService<graphics::Viewport>().getVisibleRect().width;
    EXPECT_EQ(render({.bloomStrength = 0.8F, .bloomRadius = 8.0F / halfTexelsPerUnit}).passes, plain.passes + 6U);
    EXPECT_EQ(render({.bloomStrength = 0.8F, .bloomRadius = 64.0F / halfTexelsPerUnit}).passes, plain.passes + 4U + 2U * 4U);

    // A lookup texture is as wide as its height squared.
    const graphics::Texture lut = fixture.engine().getGraphics().createTexture(graphics::Image(16, 4, math::Color::white()));
    const graphics::Texture wrong = fixture.engine().getGraphics().createTexture(graphics::Image(16, 16, math::Color::white()));
    EXPECT_EQ(render({.colorLut = lut, .colorLutStrength = 0.5F}).passes, plain.passes);
    Renderer2D& renderer = fixture.engine().getService<Renderer2D>();
    EXPECT_THROW(renderer.beginWorld(Camera2D{}, {.postProcess = PostProcess2D{.colorLut = wrong}}), std::invalid_argument);
    EXPECT_THROW(renderer.beginWorld(Camera2D{}, {.postProcess = PostProcess2D{.colorLut = lut, .colorLutStrength = 2.0F}}), std::invalid_argument);
    EXPECT_THROW(renderer.beginWorld(Camera2D{}, {.postProcess = PostProcess2D{.bloomRadius = 0.0F}}), std::invalid_argument);
    EXPECT_THROW(renderer.beginWorld(Camera2D{}, {.postProcess = PostProcess2D{.blur = -1.0F}}), std::invalid_argument);
    EXPECT_THROW(renderer.beginWorld(Camera2D{}, {.postProcess = PostProcess2D{.grain = 1.5F}}), std::invalid_argument);
}

TEST(ScreenEffects2DTest, SpriteEffectsDrawInOneCallPerTexture) {
    test::EngineFixture fixture;
    const graphics::Texture texture = fixture.engine().getGraphics().createTexture(graphics::Image(16, 16, math::Color::white()));
    // clang-format off
    const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<Renderer2D>();
        renderer.beginWorld(Camera2D{});

        for (int index = 0; index < 4; ++index) {
            renderer.draw({.texture = texture, .position = {static_cast<float>(index) * 20.0F, 0.0F}, .effect = {.dissolve = 0.25F * static_cast<float>(index), .outlineWidth = 2.0F, .glowSize = static_cast<float>(index) * 3.0F}});
        }

        renderer.draw({.texture = texture});
        renderer.beginWorld(Camera2D{}, {.ambientLight = math::Color::black()});
        renderer.draw({.texture = texture, .effect = {.glowSize = 8.0F, .glowColor = math::Color{1.0F, 0.8F, 0.2F, 1.0F}}});
    });
    // clang-format on
    EXPECT_EQ(stats.sprites, 6U);
    EXPECT_EQ(stats.instances, 11U);

    Renderer2D& renderer = fixture.engine().getService<Renderer2D>();
    renderer.beginScreen();
    EXPECT_THROW(renderer.draw({.texture = texture, .effect = {.dissolve = 2.0F}}), std::invalid_argument);
    EXPECT_THROW(renderer.draw({.texture = texture, .effect = {.outlineWidth = 65.0F}}), std::invalid_argument);
    EXPECT_THROW(renderer.draw({.texture = texture, .effect = {.dissolve = 0.5F}, .order = {.partMask = texture}}), std::invalid_argument);
    fixture.frames(1);
}

} // namespace haylen::graphics2d
