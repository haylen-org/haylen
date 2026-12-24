#pragma once

#include <cstddef>
#include <vector>

#include "haylen/3d/gltf/Limits.hpp"

namespace haylen::lua::gltf {

// The run of the readers of extensions over one document, which its user value holds while they run.
struct ExtensionReading {
    haylen::gltf::Limits limits;

    // The accessors that took bytes from a reader, whose data is checked once every reader ran.
    std::vector<std::size_t> filled;
};

} // namespace haylen::lua::gltf
