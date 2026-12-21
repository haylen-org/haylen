#pragma once

#include <cstddef>
#include <span>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/math/Obb3D.hpp"

namespace haylen::graphics3d {

// Writes the boxes where a material of the water surface shader of the engine never shows its water, such as the dry hold of a boat that floats on it, which the exclusions of the water of 3D physics give where they lie in each frame. The water inside a box is cut away in every pass, so the floor of a dry hold shows through the waves around it, at any angle of the boat and of the camera.
class WaterExclusions3D final {
  public:
    // The most boxes that the water surface shader cuts away.
    static constexpr std::size_t kMaxBoxes = 8;

    // Writes the boxes in the world into the uniforms of the material, without allocating. Throws `std::invalid_argument` for a material whose shader has no exclusions of water, more than `kMaxBoxes` boxes or a box whose numbers are not finite or whose half extents are not above zero.
    static void write(Material3D& material, std::span<const math::Obb3D> boxes);

  private:
    static constexpr std::size_t kRowsPerBox = 3;
};

} // namespace haylen::graphics3d
