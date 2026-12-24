#pragma once

#include <optional>
#include <string_view>

#include "haylen/2d/animation/SpriteFrame2D.hpp"
#include "haylen/2d/graphics/Sprite2D.hpp"
#include "haylen/2d/graphics/SpriteFlip2D.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// A frame of an atlas or an animation as a sprite shows it: the region of the texture the frame keeps, at its trimmed size, with its pivot, and the places of its boxes and points around the sprite that shows it. A region views a frame that outlives it.
class AtlasRegion2D final {
  public:
    explicit AtlasRegion2D(const animation2d::SpriteFrame2D& regionFrame) noexcept : frame(&regionFrame) {}

    // Sets the texture, source, size and pivot of the sprite. The pivot is the pivot of the frame, or the share `pivot` of the untrimmed frame, so trimmed frames stay in place, mirrored where the sprite flips. Position, scale, rotation, color and flips stay untouched.
    void apply(Sprite2D& sprite, const graphics::Texture& texture, math::Vec2 pivot) const;

    // The pivot that `apply` gives a sprite with the flips, as a share of the trimmed frame.
    [[nodiscard]] math::Vec2 getPivot(math::Vec2 pivot, SpriteFlip2D flip) const noexcept;

    // Returns the box of the frame with the name in the world, around a sprite placed, sized, scaled, turned and flipped as the sprite is, or nothing when the frame has no such box. A turned box returns the rectangle around its corners.
    [[nodiscard]] std::optional<math::Rect2D> getBox(std::string_view name, const Sprite2D& sprite) const;
    [[nodiscard]] std::optional<math::Vec2> getPoint(std::string_view name, const Sprite2D& sprite) const;

  private:
    // Mirrors a share of the trimmed frame across the axes the sprite flips.
    [[nodiscard]] static math::Vec2 mirror(math::Vec2 share, SpriteFlip2D flip) noexcept;

    // Maps a point of the untrimmed frame into the world through the sprite.
    [[nodiscard]] math::Vec2 place(math::Vec2 point, const Sprite2D& sprite) const;

    const animation2d::SpriteFrame2D* frame;
};

} // namespace haylen::graphics2d
