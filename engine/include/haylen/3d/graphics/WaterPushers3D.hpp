#pragma once

#include <cstddef>
#include <span>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Writes what pushes the water of a material of the water surface shader of the engine, such as a boat, a duck or a person who wades through it. The water sinks under a pusher and rises in a ring with foam around it. What floats on the water of 3D physics keeps to the waves alone.
class WaterPushers3D final {
  public:
    // The most pushers of one material.
    static constexpr std::size_t kMaxPushers = 8;

    // A pusher in the world: where it stands, its radius in meters and how deep the water sinks under it in meters.
    struct Pusher {
        math::Vec3 center{};
        float radius = 0.5F;
        float depth = 0.1F;
    };

    // Writes the pushers into the uniforms of the material, without allocating, and an empty list takes them away. Throws `std::invalid_argument` for a material whose shader takes no pushers, more than `kMaxPushers` pushers or one with a number that is not finite, a radius that is not above 0 or a depth below 0.
    static void write(Material3D& material, std::span<const Pusher> pushers);
};

} // namespace haylen::graphics3d
