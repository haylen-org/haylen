#include "haylen/graphics/ComponentTextures.hpp"

#include <optional>
#include <utility>

#include "haylen/assets/Manager.hpp"
#include "haylen/graphics/TextureAssetOptions.hpp"

namespace haylen::graphics {

void ComponentTextures::resolve(assets::Manager& assets, Texture& texture, const std::string& path, Texture::Filter filter, Texture::Wrap wrap) {
    const Texture::Options options = texture.getOptions();
    const bool current = path.empty() || (options.filter == filter && options.wrapU == wrap);
    Texture resolved = current ? texture : Texture();
    resolve(assets, resolved, path, {.filter = filter, .wrapU = wrap, .wrapV = wrap});
    texture = std::move(resolved);
}

void ComponentTextures::resolve(assets::Manager& assets, Texture& texture, const std::string& path, const Texture::Options& options) {
    const bool kept = texture.isValid() ? texture.getPath() == path : path.empty();
    if (kept) {
        return;
    }

    texture = path.empty() ? Texture() : assets.load<Texture>("texture", path, TextureAssetOptions::write(options));
}

core::Json ComponentTextures::writeOptions(std::optional<Texture::Filter> filter, Texture::Wrap wrap) {
    return TextureAssetOptions::write({.filter = filter, .wrapU = wrap, .wrapV = wrap});
}

void ComponentTextures::describe(const Texture& texture, std::string& path, std::optional<Texture::Filter>& filter, Texture::Wrap& wrap) {
    const Texture::Options options = texture.getOptions();
    path = std::string(texture.getPath());
    filter = options.filter;
    wrap = options.wrapU;
}

} // namespace haylen::graphics
