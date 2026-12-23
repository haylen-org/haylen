#pragma once

#include <array>
#include <cstddef>
#include <string_view>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/GerstnerWaves3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics3d {

// Writes Gerstner waves into a material of the water surface shader of the engine, the same sums that `math::GerstnerWaves3D` gives the physics, so a body that floats on the water of a force field rides the waves that show. The water draws its waves at the time that each write gives it, such as the time of the waves of the field, and keeps the time of the write before for its motion vectors.
class WaterWaves3D final {
  public:
    // The most waves that the water surface shader draws.
    static constexpr std::size_t kMaxWaves = 16;

    // Writes the waves at the time in seconds into the uniforms of the material, without allocating. The origin is where the zero of the render world lies in the space of the waves, such as the origin of the tree of its nodes, so the waves, the ripples and the foam stay in place as that origin moves. Throws `std::invalid_argument` for a material whose shader has no waves of water, more than `kMaxWaves` waves or a time or an origin that is not finite.
    static void write(Material3D& material, const math::GerstnerWaves3D& waves, float time, const math::DVec3& origin = {});

  private:
    static constexpr std::size_t kRowsPerWave = 2;
    static constexpr double kTurn = static_cast<double>(math::Math::kTau);

    // The ripples and the octaves of the foam of the shader: how fast the phase of each ripple turns along `x` and `z`, and how many cells of noise lie in the size of a ripple.
    static constexpr std::array<math::Vec2, 4> kRipples{{{1.7F, 0.0F}, {0.0F, 2.3F}, {3.1F, 3.1F}, {2.7F, -2.7F}}};
    static constexpr std::array<float, 3> kFoamCells{2.0F, 5.3F, 11.0F};

    // Writes how far the ripples and the noise of the foam lie from those of the zero of the waves.
    static void writePlace(Material3D& material, const math::DVec3& origin);

    // The value of a row of four numbers that the material keeps.
    [[nodiscard]] static std::array<float, 4> readRow(const Material3D& material, std::string_view name);

    // The time of the write before, which the uniform `water_count` keeps in its second number while its fourth is 1.
    [[nodiscard]] static float readPreviousTime(const Material3D& material, float time);
};

} // namespace haylen::graphics3d
