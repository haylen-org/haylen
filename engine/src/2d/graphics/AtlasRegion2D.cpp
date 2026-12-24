#include "haylen/2d/graphics/AtlasRegion2D.hpp"

#include <array>

#include "haylen/math/Geometry2D.hpp"

namespace haylen::graphics2d {

void AtlasRegion2D::apply(Sprite2D& sprite, const graphics::Texture& texture, math::Vec2 pivot) const {
    sprite.texture = texture;
    sprite.source = frame->source;
    sprite.outline = frame->outline;
    sprite.size = frame->source.getSize();
    sprite.pivot = getPivot(pivot, sprite.flip);
}

math::Vec2 AtlasRegion2D::getPivot(math::Vec2 pivot, SpriteFlip2D flip) const noexcept {
    const math::Vec2 anchor = frame->pivot.value_or(pivot * frame->originalSize);
    return mirror((anchor - frame->offset) / frame->source.getSize(), flip);
}

math::Vec2 AtlasRegion2D::mirror(math::Vec2 share, SpriteFlip2D flip) noexcept {
    if (flip.horizontal) {
        share.x = 1.0F - share.x;
    }

    if (flip.vertical) {
        share.y = 1.0F - share.y;
    }

    return share;
}

// The point goes from the untrimmed frame to the drawn quad, mirrored as the sprite flips, then around the pivot of the sprite at its size, scale and rotation.
math::Vec2 AtlasRegion2D::place(math::Vec2 point, const Sprite2D& sprite) const {
    const math::Vec2 sourceSize = frame->source.getSize();
    const math::Vec2 share = mirror((point - frame->offset) / sourceSize, sprite.flip);
    const math::Vec2 size = (sprite.size.isZero() ? sourceSize : sprite.size) * sprite.scale;
    return sprite.position + ((share - sprite.pivot) * size).rotated(sprite.rotation);
}

std::optional<math::Rect2D> AtlasRegion2D::getBox(std::string_view name, const Sprite2D& sprite) const {
    const animation2d::SpriteFrame2D::Box* box = frame->findBox(name);
    if (box == nullptr) {
        return std::nullopt;
    }

    const math::Rect2D& area = box->area;
    const std::array<math::Vec2, 4> corners{place(area.getMin(), sprite), place({area.getRight(), area.y}, sprite), place(area.getMax(), sprite), place({area.x, area.getBottom()}, sprite)};
    return math::Geometry2D::bounds(corners);
}

std::optional<math::Vec2> AtlasRegion2D::getPoint(std::string_view name, const Sprite2D& sprite) const {
    const animation2d::SpriteFrame2D::Point* point = frame->findPoint(name);
    if (point == nullptr) {
        return std::nullopt;
    }

    return place(point->position, sprite);
}

} // namespace haylen::graphics2d
