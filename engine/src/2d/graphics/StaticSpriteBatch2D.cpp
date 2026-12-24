#include "haylen/2d/graphics/StaticSpriteBatch2D.hpp"

#include "2d/graphics/StaticBatchResource2D.hpp"

namespace haylen::graphics2d {

std::size_t StaticSpriteBatch2D::size() const noexcept {
    return resource ? resource->count : 0;
}

math::Rect2D StaticSpriteBatch2D::getBounds() const noexcept {
    return resource ? resource->bounds : math::Rect2D{};
}

const graphics::Texture& StaticSpriteBatch2D::getTexture() const noexcept {
    static const graphics::Texture& kEmpty = *new const graphics::Texture();
    return resource ? resource->texture : kEmpty;
}

} // namespace haylen::graphics2d
