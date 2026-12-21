#include "2d/graphics/NodeTextures2D.hpp"

#include "haylen/assets/Manager.hpp"
#include "haylen/graphics/TextureAssetOptions.hpp"

namespace haylen::graphics2d {

void NodeTextures2D::resolve(assets::Manager& assets, graphics::Texture& texture, const std::string& path, graphics::Texture::Filter filter, graphics::Texture::Wrap wrap) {
    if (!texture.isValid() && path.empty()) {
        return;
    }

    if (texture.isValid()) {
        const graphics::Texture::Options options = texture.getOptions();
        if (texture.getLabel() == path && options.filter == filter && options.wrapU == wrap) {
            return;
        }
    }

    if (path.empty()) {
        texture = {};
        return;
    }

    texture = assets.load<graphics::Texture>("texture", path, graphics::TextureAssetOptions::write({.filter = filter, .wrapU = wrap, .wrapV = wrap}));
}

void NodeTextures2D::describe(const graphics::Texture& texture, std::string& path, graphics::Texture::Filter& filter, graphics::Texture::Wrap& wrap) {
    const graphics::Texture::Options options = texture.getOptions();
    path = std::string(texture.getLabel());
    filter = options.filter;
    wrap = options.wrapU;
}

} // namespace haylen::graphics2d
