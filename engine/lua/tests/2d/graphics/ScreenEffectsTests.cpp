#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/2d/graphics/Camera.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/SpriteBatch.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "support/FrameRenderer.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics2d {

TEST(ScreenEffects2DTest, CameraFlashFadesOverWorldCanvases) {
    haylen::graphics2d::Camera camera;
    EXPECT_EQ(camera.getFlash().a, 0.0F);
    camera.flash(haylen::math::Color{1.0F, 1.0F, 1.0F, 0.8F}, 0.5F);
    EXPECT_FLOAT_EQ(camera.getFlash().a, 0.8F);
    camera.update(0.25F);
    EXPECT_FLOAT_EQ(camera.getFlash().a, 0.2F);
    camera.update(0.5F);
    EXPECT_EQ(camera.getFlash(), haylen::math::Color::transparent());

    test::LuaFixture fixture;
    const haylen::graphics::Texture texture = fixture.engine().getGraphics().createTexture(haylen::graphics::Image(4, 4, haylen::math::Color::white()));
    camera.flash(haylen::math::Color::white(), 1.0F);
    // clang-format off
    const haylen::graphics2d::Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&](haylen::core::Engine& engine) {
        haylen::graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer();
        renderer.beginWorld(camera);
        renderer.draw({.texture = texture});
        renderer.beginWorld(haylen::graphics2d::Camera{});
        renderer.draw({.texture = texture});
    });
    // clang-format on
    EXPECT_EQ(stats.sprites, 3U);
}

TEST(ScreenEffects2DTest, DistortionDrawsGoIntoTheMapOfCompositedCanvases) {
    test::LuaFixture fixture;
    const haylen::graphics::Texture texture = fixture.engine().getGraphics().createTexture(haylen::graphics::Image(4, 4, haylen::math::Color::white()));
    const haylen::graphics2d::DrawOrder bending{.distortion = 0.5F};

    // A plain canvas has no distortion map and skips the draws, and a composited one renders them in a pass of their own.
    // clang-format off
    const haylen::graphics2d::Renderer2D::Stats plain = test::FrameRenderer::renderOnce(fixture, [&](haylen::core::Engine& engine) {
        haylen::graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer();
        renderer.beginWorld(haylen::graphics2d::Camera{});
        renderer.draw({.texture = texture, .order = bending});
        renderer.drawCircle({}, 20.0F, haylen::math::Color::white(), bending);
    });
    std::size_t visible = 0;
    const haylen::graphics2d::Renderer2D::Stats bent = test::FrameRenderer::renderOnce(fixture, [&](haylen::core::Engine& engine) {
        haylen::graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer();
        renderer.beginWorld(haylen::graphics2d::Camera{}, {.postProcess = haylen::graphics2d::PostProcess{.distortion = 32.0F}});
        renderer.draw({.texture = texture});
        renderer.draw({.texture = texture, .order = bending});
        renderer.drawBatch(texture, std::vector<haylen::graphics2d::SpriteInstance>(3, haylen::graphics2d::SpriteInstance{.size = {8.0F, 8.0F}}), bending);
        renderer.drawCircle({}, 20.0F, haylen::math::Color::white(), bending);
        renderer.visitDrawn([&](const haylen::graphics2d::Renderer2D::Drawn&) { ++visible; });
    });
    const haylen::graphics2d::Renderer2D::Stats flat = test::FrameRenderer::renderOnce(fixture, [&](haylen::core::Engine& engine) {
        haylen::graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer();
        renderer.beginWorld(haylen::graphics2d::Camera{}, {.postProcess = haylen::graphics2d::PostProcess{.distortion = 32.0F}});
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
        return test::FrameRenderer::renderOnce(fixture, [&, distance](haylen::core::Engine& engine) {
            haylen::graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer();
            renderer.beginWorld(haylen::graphics2d::Camera{}, {.postProcess = haylen::graphics2d::PostProcess{.distortion = distance}});
            renderer.draw({.texture = texture, .order = bending});
        }).passes;
    };
    // clang-format on
    EXPECT_GT(bend(64.0F), bend(4.0F));

    haylen::graphics2d::Renderer2D& renderer = fixture.engine().getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer();
    renderer.beginWorld(haylen::graphics2d::Camera{}, {.ambientLight = haylen::math::Color::white()});
    const haylen::graphics2d::StaticSpriteBatch baked = renderer.createStaticBatch(texture, std::vector<haylen::graphics2d::SpriteInstance>(1, haylen::graphics2d::SpriteInstance{.size = {4.0F, 4.0F}}));
    EXPECT_THROW(renderer.drawStatic(baked, bending), std::invalid_argument);
    EXPECT_THROW(renderer.drawText(*fixture.engine().getService<haylen::text::FontLibrary>().getDefaultFont(), "Bent", {}, {}, bending), std::invalid_argument);
    fixture.frames(1);
}

TEST(ScreenEffects2DTest, BloomAndBlurAddPassesAtHalfTheSize) {
    test::LuaFixture fixture;
    const haylen::graphics::Texture texture = fixture.engine().getGraphics().createTexture(haylen::graphics::Image(4, 4, haylen::math::Color::white()));
    // clang-format off
    const auto render = [&](const haylen::graphics2d::PostProcess& post) {
        return test::FrameRenderer::renderOnce(fixture, [&, post](haylen::core::Engine& engine) {
            haylen::graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer();
            renderer.beginWorld(haylen::graphics2d::Camera{}, {.postProcess = post});
            renderer.draw({.texture = texture});
        });
    };
    // clang-format on
    const haylen::graphics2d::Renderer2D::Stats plain = render({});
    const haylen::graphics2d::Renderer2D::Stats lens = render({.chromaticAberration = 4.0F, .pixelate = 6.0F});
    const haylen::graphics2d::Renderer2D::Stats bloom = render({.bloomStrength = 0.8F, .bloomRadius = 4.0F});
    const haylen::graphics2d::Renderer2D::Stats both = render({.blur = 4.0F, .bloomStrength = 0.8F, .bloomRadius = 4.0F});

    // The lens effects live in the composite, and a narrow bloom or blur shrinks once and blurs twice after the first stage.
    EXPECT_EQ(lens.passes, plain.passes);
    EXPECT_EQ(render({.grain = 0.3F, .dither = true}).passes, plain.passes);
    EXPECT_EQ(bloom.passes, plain.passes + 4U);
    EXPECT_EQ(both.passes, plain.passes + 7U);
    EXPECT_EQ(both.drawCalls, plain.drawCalls + 7U);

    // A radius that spans more than four texels of the half-size image shrinks on to a smaller size and grows back for every halving it needs, so its taps never lie more than a texel apart.
    const float halfTexelsPerUnit = std::floor(fixture.device().getFramebufferSize().x * 0.5F) / fixture.engine().getService<haylen::graphics::Viewport>().getVisibleRect().width;
    EXPECT_EQ(render({.bloomStrength = 0.8F, .bloomRadius = 8.0F / halfTexelsPerUnit}).passes, plain.passes + 6U);
    EXPECT_EQ(render({.bloomStrength = 0.8F, .bloomRadius = 64.0F / halfTexelsPerUnit}).passes, plain.passes + 4U + 2U * 4U);

    // A lookup texture is as wide as its height squared.
    const haylen::graphics::Texture lut = fixture.engine().getGraphics().createTexture(haylen::graphics::Image(16, 4, haylen::math::Color::white()));
    const haylen::graphics::Texture wrong = fixture.engine().getGraphics().createTexture(haylen::graphics::Image(16, 16, haylen::math::Color::white()));
    EXPECT_EQ(render({.colorLut = lut, .colorLutStrength = 0.5F}).passes, plain.passes);
    haylen::graphics2d::Renderer2D& renderer = fixture.engine().getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer();
    EXPECT_THROW(renderer.beginWorld(haylen::graphics2d::Camera{}, {.postProcess = haylen::graphics2d::PostProcess{.colorLut = wrong}}), std::invalid_argument);
    EXPECT_THROW(renderer.beginWorld(haylen::graphics2d::Camera{}, {.postProcess = haylen::graphics2d::PostProcess{.colorLut = lut, .colorLutStrength = 2.0F}}), std::invalid_argument);
    EXPECT_THROW(renderer.beginWorld(haylen::graphics2d::Camera{}, {.postProcess = haylen::graphics2d::PostProcess{.bloomRadius = 0.0F}}), std::invalid_argument);
    EXPECT_THROW(renderer.beginWorld(haylen::graphics2d::Camera{}, {.postProcess = haylen::graphics2d::PostProcess{.blur = -1.0F}}), std::invalid_argument);
    EXPECT_THROW(renderer.beginWorld(haylen::graphics2d::Camera{}, {.postProcess = haylen::graphics2d::PostProcess{.grain = 1.5F}}), std::invalid_argument);
}

TEST(ScreenEffects2DTest, SpriteEffectsDrawInOneCallPerTexture) {
    test::LuaFixture fixture;
    const haylen::graphics::Texture texture = fixture.engine().getGraphics().createTexture(haylen::graphics::Image(16, 16, haylen::math::Color::white()));
    // clang-format off
    const haylen::graphics2d::Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&](haylen::core::Engine& engine) {
        haylen::graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer();
        renderer.beginWorld(haylen::graphics2d::Camera{});

        for (int index = 0; index < 4; ++index) {
            renderer.draw({.texture = texture, .position = {static_cast<float>(index) * 20.0F, 0.0F}, .effect = {.dissolve = 0.25F * static_cast<float>(index), .outlineWidth = 2.0F, .glowSize = static_cast<float>(index) * 3.0F}});
        }

        renderer.draw({.texture = texture});
        renderer.beginWorld(haylen::graphics2d::Camera{}, {.ambientLight = haylen::math::Color::black()});
        renderer.draw({.texture = texture, .effect = {.glowSize = 8.0F, .glowColor = haylen::math::Color{1.0F, 0.8F, 0.2F, 1.0F}}});
    });
    // clang-format on
    EXPECT_EQ(stats.sprites, 6U);
    EXPECT_EQ(stats.instances, 11U);

    haylen::graphics2d::Renderer2D& renderer = fixture.engine().getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer();
    renderer.beginScreen();
    EXPECT_THROW(renderer.draw({.texture = texture, .effect = {.dissolve = 2.0F}}), std::invalid_argument);
    EXPECT_THROW(renderer.draw({.texture = texture, .effect = {.outlineWidth = 65.0F}}), std::invalid_argument);
    EXPECT_THROW(renderer.draw({.texture = texture, .effect = {.dissolve = 0.5F}, .order = {.partMask = texture}}), std::invalid_argument);
    fixture.frames(1);
}

TEST(ScreenEffects2DTest, LuaReachesFlashDistortionPostProcessingAndSpriteEffects) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        graphics = require('haylen.graphics')
        graphics2d = require('haylen.graphics2d')
        camera = graphics2d.newCamera()
        camera:flash('#C0FFFFFF', 0.5)
        hero = graphics2d.newSprite(graphics.whiteTexture(), {x = 10, width = 32, height = 32, effect = {dissolve = 0.5, dissolveColor = '#FFFF8000', outlineWidth = 2}})
        lut = graphics.newTexture(16, 4)
        require('haylen.scene').push({render = function()
            graphics2d.beginWorld(camera, {postProcess = {distortion = 20, chromaticAberration = 3, pixelate = 4, blur = 6, bloomStrength = 0.6, bloomThreshold = 0.7, bloomRadius = 10, colorLut = lut, colorLutStrength = 0.5, grain = 0.2, dither = true}})
            lit = graphics2d.canvasLit()
            hero:draw()
            graphics2d.draw(graphics.whiteTexture(), 0, 0, {width = 40, height = 40, distortion = 0.8})
            graphics2d.draw(graphics.whiteTexture(), 0, 0, {effect = {glowSize = 6, glowColor = '#FFFFD040'}})
        end})
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(lit) .. ' ' .. graphics2d.stats().sprites"), "false 4");
    EXPECT_EQ(fixture.lua("return camera:flashColor().a > 0 and camera:flashColor().a < 0.76"), "true");
    EXPECT_EQ(fixture.lua("local e = hero.effect return e.dissolve .. ' ' .. e.dissolveColor:toHex() .. ' ' .. e.outlineWidth .. ' ' .. e.glowSize"), "0.5 #FFFF8000 2.0 0.0");
    EXPECT_EQ(fixture.lua("hero.effect = {glowSize = 4} hero.distortion = 0.5 return hero.effect.glowSize .. ' ' .. hero.distortion"), "4.0 0.5");
    EXPECT_NE(fixture.lua("hero.effect = {dissolve = 3}").find("dissolve and a dissolve edge from 0 to 1"), std::string::npos);
    EXPECT_NE(fixture.lua("hero.effect = {melt = 1}").find("Unknown option \"melt\""), std::string::npos);
}

} // namespace haylen::lua::graphics2d
