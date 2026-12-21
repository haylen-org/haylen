#pragma once

#include <string>

#include "haylen/graphics/Texture.hpp"

namespace haylen::assets {
class Manager;
}

namespace haylen::graphics2d {

// The texture that a component of 2D nodes names by its package path with its filter and wrap, such as the texture of a sprite or of a frame, which the component loads again only when one of them changes. A texture made in code has no path, and the component keeps it while its path stays empty.
class NodeTextures2D final {
  public:
    // Loads the texture of the path, filter and wrap into `texture` unless it holds that texture already, or empties it for an empty path when it holds a texture of a path.
    static void resolve(assets::Manager& assets, graphics::Texture& texture, const std::string& path, graphics::Texture::Filter filter, graphics::Texture::Wrap wrap);

    // Writes the path, filter and wrap that name a texture, the path empty for a texture made in code.
    static void describe(const graphics::Texture& texture, std::string& path, graphics::Texture::Filter& filter, graphics::Texture::Wrap& wrap);
};

} // namespace haylen::graphics2d
