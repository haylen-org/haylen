#pragma once

#include <memory>

#include "haylen/2d/graphics/DrawOrder2D.hpp"
#include "haylen/2d/graphics/PartColors2D.hpp"
#include "haylen/2d/graphics/SpriteEffect2D.hpp"
#include "haylen/2d/graphics/SpriteFlip2D.hpp"
#include "haylen/graphics/ImageOutline.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// Immediate sprite draw. An empty size draws the source rectangle at its pixel size multiplied by the scale. The part colors recolor the sprite where the part mask of its order marks its parts, and an active effect dissolves, outlines or lights up the sprite. An outline of the source, which `AtlasRegion2D::apply` sets with the source of a frame that has one, draws the polygon of the outline instead of the whole rectangle, so the GPU fills none of its transparent corners, while a sprite with an effect draws its rectangle, since the outline and the glow of the effect reach past the pixels of the source.
struct Sprite2D {
    graphics::Texture texture{};
    math::Rect2D source{};
    math::Vec2 position{};
    math::Vec2 size{};
    math::Vec2 scale{1.0F, 1.0F};
    math::Vec2 pivot{0.5F, 0.5F};
    float rotation = 0.0F;
    float tilt = 0.0F;
    math::Color color = math::Color::white();
    math::Color flash = math::Color::transparent();
    SpriteFlip2D flip{};
    PartColors2D partColors{};
    SpriteEffect2D effect{};
    DrawOrder2D order{};
    std::shared_ptr<const graphics::ImageOutline> outline{};
};

} // namespace haylen::graphics2d
