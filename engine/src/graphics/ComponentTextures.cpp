#include "haylen/graphics/ComponentTextures.hpp"

#include "haylen/assets/Manager.hpp"
#include "haylen/graphics/TextureAssetOptions.hpp"

namespace haylen::graphics {

void ComponentTextures::resolve(assets::Manager& assets, Texture& texture, const std::string& path, Texture::Filter filter, Texture::Wrap wrap) {
    if (!texture.isValid() && path.empty()) {
        return;
    }

    if (texture.isValid()) {
        const Texture::Options options = texture.getOptions();
        if (texture.getLabel() == path && options.filter == filter && options.wrapU == wrap) {
            return;
        }
    }

    if (path.empty()) {
        texture = {};
        return;
    }

    texture = assets.load<Texture>("texture", path, TextureAssetOptions::write({.filter = filter, .wrapU = wrap, .wrapV = wrap}));
}

void ComponentTextures::describe(const Texture& texture, std::string& path, Texture::Filter& filter, Texture::Wrap& wrap) {
    const Texture::Options options = texture.getOptions();
    path = std::string(texture.getLabel());
    filter = options.filter;
    wrap = options.wrapU;
}

} // namespace haylen::graphics
