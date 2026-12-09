#pragma once

#include <cstddef>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/math/GerstnerWaves3D.hpp"

namespace haylen::graphics3d {

// Writes Gerstner waves into a material of the water surface shader of the engine, the same sums that `math::GerstnerWaves3D` gives the physics, so a body that floats on the water of a force field rides the waves that show. The water draws its waves at the time that each write gives it, such as the time of the waves of the field, and keeps the time of the write before for its motion vectors.
class WaterWaves3D final {
  public:
    // The most waves that the water surface shader draws.
    static constexpr std::size_t kMaxWaves = 16;

    // Writes the waves at the time in seconds into the uniforms of the material, without allocating. Throws `std::invalid_argument` for a material whose shader has no waves of water, more than `kMaxWaves` waves or a time that is not finite.
    static void write(Material3D& material, const math::GerstnerWaves3D& waves, float time);

  private:
    static constexpr std::size_t kRowsPerWave = 2;

    // The time of the write before, which the uniform `water_count` keeps in its second number while its fourth is 1.
    [[nodiscard]] static float readPreviousTime(const Material3D& material, float time);
};

} // namespace haylen::graphics3d
