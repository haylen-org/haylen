#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "haylen/core/Json.hpp"

namespace haylen::gltf {

// A set of root nodes that show together, with the image-based light of `EXT_lights_image_based` around them by its place among the image lights of the document, or none, and the global emitters of `KHR_audio_emitter` that sound while it shows. Several scenes may share nodes.
struct GltfScene3D {
    std::string name;
    std::vector<std::size_t> nodes;
    std::optional<std::size_t> imageLight;
    std::vector<std::size_t> audioEmitters;
    core::Json extras;
    core::Json extensions;
};

} // namespace haylen::gltf
