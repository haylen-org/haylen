#pragma once

#include <cstddef>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The hits that a material of the energy surface shader of the engine shows, such as a shield that a shot reaches: each one starts a ring that spreads from its point and fades.
class ShieldHits3D final {
  public:
    // The most hits that a material shows at once.
    static constexpr std::size_t kMaxHits = 8;

    // Adds a hit at a point in the space of the mesh, at the time of the world in seconds, in the place of the oldest one. Throws `std::invalid_argument` for a material whose shader shows no hits, a point that is not finite or a time that is not a finite number above 0.
    static void add(Material3D& material, math::Vec3 point, float time);
};

} // namespace haylen::graphics3d
