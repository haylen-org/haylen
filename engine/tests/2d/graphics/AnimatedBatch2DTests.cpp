#include <gtest/gtest.h>

#include <array>
#include <stdexcept>
#include <vector>

#include "haylen/2d/animation/Animation.hpp"
#include "haylen/2d/animation/BatchAnimator2D.hpp"
#include "haylen/2d/graphics/AnimatedBatch2D.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Image.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"

namespace haylen::graphics2d {

class AnimatedBatch2DTest : public ::testing::Test {
  protected:
    // Four frames of 16 by 16 in a row, the third trimmed to its right half with a pivot on its bottom middle.
    [[nodiscard]] static animation2d::Animation makeStrip(const graphics::Texture& texture, animation2d::Animation::Loop loop) {
        animation2d::Animation animation{.texture = texture, .loop = loop};
        for (int index = 0; index < 4; ++index) {
            animation.frames.push_back({.source = {static_cast<float>(index) * 16.0F, 0.0F, 16.0F, 16.0F}, .originalSize = {16.0F, 16.0F}, .duration = 0.1F});
        }

        animation.frames[2].source = {40.0F, 0.0F, 8.0F, 16.0F};
        animation.frames[2].offset = {8.0F, 0.0F};
        animation.frames[2].pivot = math::Vec2{8.0F, 16.0F};
        return animation;
    }
};

TEST_F(AnimatedBatch2DTest, ShowsTheFrameEverySpritePlaysScaledAndMirrored) {
    test::EngineFixture fixture;
    const graphics::Texture texture = fixture.engine().getGraphics().createTexture(graphics::Image(64, 16));
    AnimatedBatch2D batch(texture);
    batch.addAnimation("walk", makeStrip(texture, animation2d::Animation::Loop::Loop));
    const std::size_t slow = batch.add({.position = {10.0F, 20.0F}}, "walk", 0.5F);
    const std::size_t fast = batch.add({.flip = {.horizontal = true}}, "walk", 2.0F);
    batch.setScale(fast, {2.0F, 3.0F});
    batch.getAnimator().update(0.11F);
    EXPECT_EQ(batch.get(slow).position, math::Vec2(10.0F, 20.0F));
    EXPECT_EQ(batch.get(slow).source, (math::Rect2D{0.0F, 0.0F, 16.0F, 16.0F}));

    // The trimmed frame shows its own source, scaled, with its pivot mirrored by the flip.
    EXPECT_EQ(batch.get(fast).source, (math::Rect2D{40.0F, 0.0F, 8.0F, 16.0F}));
    EXPECT_EQ(batch.get(fast).size, math::Vec2(16.0F, 48.0F));
    EXPECT_EQ(batch.get(fast).pivot, math::Vec2(1.0F, 1.0F));

    // A shorter animation in place of the one a sprite plays shows the frame of its time among the new frames.
    animation2d::Animation shorter{.texture = texture, .loop = animation2d::Animation::Loop::Loop};
    shorter.frames.push_back({.source = {0.0F, 0.0F, 16.0F, 16.0F}, .originalSize = {16.0F, 16.0F}, .duration = 0.2F});
    shorter.frames.push_back({.source = {16.0F, 0.0F, 16.0F, 16.0F}, .originalSize = {16.0F, 16.0F}, .duration = 0.2F});
    batch.addAnimation("walk", shorter);
    EXPECT_EQ(batch.get(fast).source, (math::Rect2D{16.0F, 0.0F, 16.0F, 16.0F}));

    batch.remove(slow);
    EXPECT_EQ(batch.size(), 1U);
    EXPECT_EQ(batch.getAnimator().size(), 1U);
    EXPECT_EQ(batch.getScale(0), math::Vec2(2.0F, 3.0F));
}

TEST_F(AnimatedBatch2DTest, ShowsTheFramesOfLargeBatchesAdvancedOnTheJobSystem) {
    test::EngineFixture fixture;
    const graphics::Texture texture = fixture.engine().getGraphics().createTexture(graphics::Image(64, 16));
    AnimatedBatch2D serial(texture);
    AnimatedBatch2D parallel(texture);

    for (AnimatedBatch2D* batch : {&serial, &parallel}) {
        batch->addAnimation("walk", makeStrip(texture, animation2d::Animation::Loop::PingPong));

        for (int index = 0; index < 10000; ++index) {
            (void)batch->add({}, "walk", 0.5F + static_cast<float>(index % 7) * 0.25F);
        }
    }

    for (int frame = 0; frame < 30; ++frame) {
        serial.getAnimator().update(1.0F / 60.0F);
        parallel.getAnimator().update(1.0F / 60.0F, &fixture.engine().getJobs());
    }

    for (std::size_t index = 0; index < serial.size(); index += 97) {
        EXPECT_EQ(serial.get(index).source, parallel.get(index).source);
        EXPECT_EQ(serial.get(index).pivot, parallel.get(index).pivot);
    }
}

TEST_F(AnimatedBatch2DTest, DrawsEverySpriteInOneCall) {
    test::EngineFixture fixture;
    const graphics::Texture texture = fixture.engine().getGraphics().createTexture(graphics::Image(64, 16));
    AnimatedBatch2D batch(texture);
    batch.addAnimation("walk", makeStrip(texture, animation2d::Animation::Loop::Loop));

    for (int index = 0; index < 500; ++index) {
        (void)batch.add({.position = {static_cast<float>(index), 0.0F}}, "walk", static_cast<float>(index % 3));
    }

    std::vector<float> places{1.0F, 2.0F, 3.0F, 4.0F};
    batch.writeFields(places, SpriteLayout(std::array{SpriteLayout::Field::X, SpriteLayout::Field::Y}), 10);
    EXPECT_EQ(batch.get(11).position, math::Vec2(3.0F, 4.0F));
    batch.getAnimator().update(0.25F);

    // clang-format off
    const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&batch](core::Engine& engine) {
        engine.getService<graphics2d::Graphics2DPlugin>().getRenderer().beginScreen();
        batch.draw(engine.getService<graphics2d::Graphics2DPlugin>().getRenderer());
    });
    // clang-format on
    EXPECT_EQ(stats.sprites, 500U);
    EXPECT_EQ(stats.drawCalls, 1U);
}

TEST_F(AnimatedBatch2DTest, RefusesAnimationsOfAnotherTextureAndSpritesOfUnknownAnimations) {
    test::EngineFixture fixture;
    const graphics::Texture texture = fixture.engine().getGraphics().createTexture(graphics::Image(64, 16));
    const graphics::Texture other = fixture.engine().getGraphics().createTexture(graphics::Image(64, 16));
    AnimatedBatch2D batch(texture);
    batch.addAnimation("walk", makeStrip(texture, animation2d::Animation::Loop::Loop));
    EXPECT_THROW(batch.addAnimation("other", makeStrip(other, animation2d::Animation::Loop::Loop)), std::invalid_argument);
    EXPECT_FALSE(batch.getAnimator().hasAnimation("other"));
    EXPECT_THROW((void)batch.add({}, "run"), std::invalid_argument);
    EXPECT_EQ(batch.size(), 0U);
    EXPECT_EQ(batch.getAnimator().size(), 0U);
    EXPECT_THROW(batch.setScale(0, {2.0F, 2.0F}), std::out_of_range);
}

} // namespace haylen::graphics2d
