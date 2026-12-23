#pragma once

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/ClipPlanes3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"

namespace haylen::graphics3d {

// The clip planes of everything that cuts one surface: the camera that sees it, or none for a shadow, and its material.
class ClipOwners3D final {
  public:
    // Whether any of the owners holds clip planes.
    [[nodiscard]] static bool cuts(const Camera3D* sight, const Material3D& material) noexcept;

    // The planes of all the owners. Throws `std::invalid_argument`, whose sentence gives the count of each owner, when they pass `ClipPlanes3D::kMaxPlanes` together.
    [[nodiscard]] static ClipPlanes3D gather(const Camera3D* sight, const Material3D& material);
};

} // namespace haylen::graphics3d
