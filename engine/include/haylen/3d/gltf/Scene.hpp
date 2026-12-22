#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "haylen/core/Json.hpp"

namespace haylen::gltf {

// A set of root nodes that show together, with the image-based light of `EXT_lights_image_based` around them by its place among the image lights of the document, or none. Several scenes may share nodes.
struct Scene {
    std::string name;
    std::vector<std::size_t> nodes;
    std::optional<std::size_t> imageLight;
    core::Json extras;
    core::Json extensions;
};

} // namespace haylen::gltf
