#pragma once

#include <string>

#include "haylen/graphics/Texture.hpp"

namespace haylen::assets {
class Manager;
}

namespace haylen::graphics {

// The texture that a component of nodes names by its package path with its filter and wrap, such as the texture of a sprite or of a frame, which the component loads again only when one of them changes. A texture made in code has no path, and the component keeps it while its path stays empty.
class ComponentTextures final {
  public:
    // Loads the texture of the path, filter and wrap into `texture` unless it holds that texture already, or empties it for an empty path when it holds a texture of a path.
    static void resolve(assets::Manager& assets, Texture& texture, const std::string& path, Texture::Filter filter, Texture::Wrap wrap);

    // Writes the path, filter and wrap that name a texture, the path empty for a texture made in code.
    static void describe(const Texture& texture, std::string& path, Texture::Filter& filter, Texture::Wrap& wrap);
};

} // namespace haylen::graphics
