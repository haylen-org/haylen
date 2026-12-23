#include "haylen/3d/graphics/SceneDepth3D.hpp"

#include <utility>

#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics3d {

bool SceneDepth3D::isDrawn() const noexcept {
    return texture.isValid() && !texture.getResource()->isEmptied();
}

void SceneDepth3D::take(graphics::Texture drawn, const Sight& seen) noexcept {
    texture = std::move(drawn);
    sight = seen;
}

void SceneDepth3D::clear() noexcept {
    texture = {};
}

void SceneDepth3D::shiftOrigin(const math::DVec3& offset) noexcept {
    sight.eye = offset.rebase(sight.eye);
}

} // namespace haylen::graphics3d
