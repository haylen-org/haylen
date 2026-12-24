#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "haylen/3d/gltf/ExtensionDocument3D.hpp"
#include "haylen/3d/gltf/GltfLimits3D.hpp"

namespace haylen::lua::gltf {

// The run of the readers of extensions over one document, which its user value holds while they run.
struct GltfExtensionReading3D {
    haylen::gltf::GltfLimits3D limits;

    // The accessors that took bytes from a reader, whose data is checked once every reader ran.
    std::vector<std::size_t> filled;

    // The document that the readers add bytes to, whose limits are those above.
    std::optional<haylen::gltf::ExtensionDocument3D> target;
};

} // namespace haylen::lua::gltf
