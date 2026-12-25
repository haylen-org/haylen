#pragma once

#include <array>
#include <cstddef>
#include <numbers>
#include <span>
#include <string_view>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Water3D.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/GerstnerWaves3D.hpp"
#include "haylen/math/Obb3D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics3d {

class PostMaterial3D;
class WaterFlow3D;

// Writes what `Water3D` holds into the uniforms of a material of the water surface shader, without allocating, and checks it against what the shader takes.
class WaterUniforms3D final {
  public:
    // Throw `std::invalid_argument` with a sentence that says what the water takes.
    static void checkShader(const Material3D& material);
    static void checkWaves(const math::GerstnerWaves3D& waves);
    static void checkPushers(std::span<const Water3D::Pusher> pushers);
    static void checkExclusions(std::span<const math::Obb3D> boxes);

    // Writes the waves at the time in seconds and at the time of the frame before, which their motion vectors take.
    static void writeWaves(Material3D& material, const math::GerstnerWaves3D& waves, double time, double previous, const math::DVec3& origin);
    static void writePushers(Material3D& material, std::span<const Water3D::Pusher> pushers);
    static void writeExclusions(Material3D& material, std::span<const math::Obb3D> boxes);

    // Writes where the squares of the short waves lie, of the lengths in meters and the texels along a side, or that the water has none with no texels.
    static void writeDetail(Material3D& material, std::span<const float, 3> lengths, int texels, const math::DVec3& origin);

    // Writes the current that carries the ripples and the foam.
    static void writeFlow(Material3D& material, const WaterFlow3D& flow);

    // Reads the numbers of a uniform of the material.
    static void read(const Material3D& material, std::string_view name, std::span<float> values);

    // Hands the waves of the material, their numbers and their images, to a shader that pastes the block `haylen_waves3d`.
    static void copyWaves(const Material3D& material, PostMaterial3D& target);

  private:
    static constexpr std::size_t kRowsPerWave = 2;
    static constexpr std::size_t kRowsPerBox = 3;
    static constexpr double kTurn = 2.0 * std::numbers::pi;

    // The seconds after which the phases of the waves and the place of the ripples and the foam take the time that passed, which hold the pattern that a current carries a whole number of times.
    static constexpr double kWaveSpan = 256.0;

    // The ripples and the octaves of the foam of the shader: how fast the phase of each ripple turns along `x` and `z`, and how many cells of noise lie in the size of a ripple.
    static constexpr std::array<math::Vec2, 4> kRipples{{{1.7F, 0.0F}, {0.0F, 2.3F}, {3.1F, 3.1F}, {2.7F, -2.7F}}};
    static constexpr std::array<float, 3> kFoamCells{1.3F, 5.3F, 14.7F};

    // How far the phase of each ripple turns and how many cells each octave of the foam drifts along `x` while the ripples run their size, and the share of that drift along `z`.
    static constexpr std::array<double, 4> kRippleTravels{1.0, -0.8, -1.3, 1.1};
    static constexpr std::array<double, 3> kFoamTravels{0.65, -1.7, 2.3};
    static constexpr double kFoamSlant = -0.6;

    // Writes how far the ripples and the noise of the foam lie from those of the zero of the waves, after the seconds of the whole spans that passed.
    static void writePlace(Material3D& material, double passed, const math::DVec3& origin);
};

} // namespace haylen::graphics3d
