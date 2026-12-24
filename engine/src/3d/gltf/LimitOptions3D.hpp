#pragma once

#include "haylen/3d/gltf/GltfLimits3D.hpp"

namespace haylen::core {
class JsonReader;
} // namespace haylen::core

namespace haylen::gltf {

// Reads the limits that the options of a load name in their object `limits`.
class LimitOptions3D final {
  public:
    // Returns the limits of the options, where those that the object leaves out keep the values of `GltfLimits3D`, and throws for a name that is no limit.
    [[nodiscard]] static GltfLimits3D read(const core::JsonReader& options);
};

} // namespace haylen::gltf
