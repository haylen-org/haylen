#pragma once

#include <optional>
#include <string>

#include "haylen/core/Json.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::assets {
class Manager;
}

namespace haylen::graphics {

// The texture that a component of nodes names by its package path, such as the texture of a sprite, of a frame or of a decal, which the component loads again only when what names it changes. A texture made in code has no path, and the component keeps it while its path stays empty.
class ComponentTextures final {
  public:
    // Loads the texture of the path, filter and wrap into `texture` unless it holds that texture already, or empties it for an empty path when it holds a texture of a path.
    static void resolve(assets::Manager& assets, Texture& texture, const std::string& path, Texture::Filter filter, Texture::Wrap wrap);

    // Loads the texture of the path with the options into `texture` unless it holds a texture of that path already, whatever its options, or empties it for an empty path when it holds a texture of a path.
    static void resolve(assets::Manager& assets, Texture& texture, const std::string& path, const Texture::Options& options);

    // The options of the asset type `texture` that the texture of a filter and a wrap loads with, whose filter is the one of the app while it names none.
    [[nodiscard]] static core::Json writeOptions(std::optional<Texture::Filter> filter, Texture::Wrap wrap);

    // Writes the path, filter and wrap that name a texture, the path empty for a texture made in code.
    static void describe(const Texture& texture, std::string& path, std::optional<Texture::Filter>& filter, Texture::Wrap& wrap);
};

} // namespace haylen::graphics
