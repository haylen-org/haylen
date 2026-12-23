#include "haylen/3d/gltf/Texture.hpp"

namespace haylen::gltf {

std::optional<std::size_t> Texture::getImage() const {
    for (const char* extension : {"KHR_texture_basisu", "EXT_texture_webp"}) {
        if (extensions.is_object() && extensions.contains(extension)) {
            return extensions.at(extension).at("source").get<std::size_t>();
        }
    }

    return source;
}

} // namespace haylen::gltf
