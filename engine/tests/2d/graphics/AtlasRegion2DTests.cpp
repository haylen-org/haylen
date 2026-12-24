#include <gtest/gtest.h>

#include <numbers>
#include <optional>

#include "haylen/2d/animation/SpriteFrame2D.hpp"
#include "haylen/2d/graphics/AtlasRegion2D.hpp"
#include "haylen/2d/graphics/Sprite2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "support/EngineFixture.hpp"
#include "support/VectorExpectations.hpp"

namespace haylen::graphics2d {

class AtlasRegion2DTest : public ::testing::Test {
  protected:
    // A frame of 16 by 16 pixels trimmed to the 8 by 8 pixels at 2, 4, with a body box over the pixels it keeps and a hand at its right edge.
    [[nodiscard]] static animation2d::SpriteFrame2D makeTrimmedFrame() {
        return {
            .source = {40.0F, 8.0F, 8.0F, 8.0F},
            .offset = {2.0F, 4.0F},
            .originalSize = {16.0F, 16.0F},
            .boxes = {{.name = "body", .area = {2.0F, 4.0F, 8.0F, 8.0F}}},
            .points = {{.name = "hand", .position = {10.0F, 8.0F}}},
        };
    }
};

TEST_F(AtlasRegion2DTest, ShowsTrimmedFramesAtTheirPivotMirroredWhereTheSpriteFlips) {
    test::EngineFixture fixture;
    const graphics::Texture texture = fixture.engine().getGraphics().createTexture(graphics::Image(64, 32));
    const animation2d::SpriteFrame2D frame = makeTrimmedFrame();
    const AtlasRegion2D region(frame);

    Sprite2D sprite{.position = {100.0F, 50.0F}, .rotation = 0.5F};
    region.apply(sprite, texture, {0.5F, 0.5F});
    EXPECT_EQ(sprite.texture, texture);
    EXPECT_EQ(sprite.source, frame.source);
    EXPECT_EQ(sprite.size, math::Vec2(8.0F, 8.0F));
    EXPECT_EQ(sprite.pivot, math::Vec2(0.75F, 0.5F));
    EXPECT_EQ(sprite.position, math::Vec2(100.0F, 50.0F));
    EXPECT_FLOAT_EQ(sprite.rotation, 0.5F);

    sprite.flip.horizontal = true;
    region.apply(sprite, texture, {0.5F, 0.5F});
    EXPECT_EQ(sprite.pivot, math::Vec2(0.25F, 0.5F));

    // A frame with a pivot of its own keeps it, whatever pivot the caller gives.
    animation2d::SpriteFrame2D pinned = frame;
    pinned.pivot = math::Vec2{10.0F, 12.0F};
    EXPECT_EQ(AtlasRegion2D(pinned).getPivot({0.5F, 0.5F}, {}), math::Vec2(1.0F, 1.0F));
    EXPECT_EQ(AtlasRegion2D(pinned).getPivot({0.5F, 0.5F}, {.vertical = true}), math::Vec2(1.0F, 0.0F));
}

TEST_F(AtlasRegion2DTest, PlacesBoxesAndPointsThroughTheSprite) {
    const animation2d::SpriteFrame2D frame = makeTrimmedFrame();
    const AtlasRegion2D region(frame);
    Sprite2D sprite{.position = {100.0F, 50.0F}, .size = {8.0F, 8.0F}, .pivot = region.getPivot({0.5F, 0.5F}, {})};

    const std::optional<math::Rect2D> body = region.getBox("body", sprite);
    ASSERT_TRUE(body.has_value());
    EXPECT_EQ(*body, (math::Rect2D{94.0F, 46.0F, 8.0F, 8.0F}));

    const std::optional<math::Vec2> hand = region.getPoint("hand", sprite);
    ASSERT_TRUE(hand.has_value());
    test::VectorExpectations::expectNear(*hand, {102.0F, 50.0F});

    // A flipped sprite mirrors the hand around the point the sprite stands on.
    sprite.flip.horizontal = true;
    sprite.pivot = region.getPivot({0.5F, 0.5F}, sprite.flip);
    const std::optional<math::Vec2> mirrored = region.getPoint("hand", sprite);
    ASSERT_TRUE(mirrored.has_value());
    test::VectorExpectations::expectNear(*mirrored, {98.0F, 50.0F});

    // The scale and the rotation of the sprite carry the hand with it.
    sprite.flip.horizontal = false;
    sprite.pivot = region.getPivot({0.5F, 0.5F}, sprite.flip);
    sprite.scale = {2.0F, 2.0F};
    sprite.rotation = std::numbers::pi_v<float> / 2.0F;
    const std::optional<math::Vec2> turned = region.getPoint("hand", sprite);
    ASSERT_TRUE(turned.has_value());
    test::VectorExpectations::expectNear(*turned, {100.0F, 54.0F});

    EXPECT_FALSE(region.getBox("head", sprite).has_value());
    EXPECT_FALSE(region.getPoint("foot", sprite).has_value());
}

} // namespace haylen::graphics2d
