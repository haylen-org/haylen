#include "haylen/3d/graphics/AtlasModel3D.hpp"

#include "haylen/3d/graphics/ModelAtlas3D.hpp"

namespace haylen::graphics3d {

nodes3d::Node3D AtlasModel3D::getNode() const {
    return atlas->getNode(key);
}

graphics::Texture AtlasModel3D::getTexture() const {
    return atlas->getTexture(key);
}

AtlasModel3D::Sprite AtlasModel3D::getSprite() const {
    return atlas->getSprite(key);
}

void AtlasModel3D::remove() {
    atlas->remove(key);
}

bool AtlasModel3D::isRemoved() const noexcept {
    return !atlas->contains(key);
}

} // namespace haylen::graphics3d
