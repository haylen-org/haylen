#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "3d/particles/ParticleStore3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/particles/EmitterConfig3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/EasingCurve.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::particles3d {

// How a particle looks at its age, from the curves, the colors and the frames of its configuration.
class ParticleLook3D final {
  public:
    [[nodiscard]] static float getSize(const EmitterConfig3D& config, const ParticleStore3D& store, std::size_t index) noexcept;
    [[nodiscard]] static math::Color getColor(const EmitterConfig3D& config, const ParticleStore3D& store, std::size_t index) noexcept;

    // The width and the height of a particle, without the stretch of its motion.
    [[nodiscard]] static math::Vec2 getExtent(const EmitterConfig3D& config, const ParticleStore3D& store, std::size_t index) noexcept;

    // The turn of a particle in radians, in the steps of the configuration.
    [[nodiscard]] static float getRotation(const EmitterConfig3D& config, const ParticleStore3D& store, std::size_t index) noexcept;

    // The velocity that a particle moves with in the space of the particles, which the speed curve scales.
    [[nodiscard]] static math::Vec3 getVelocity(const EmitterConfig3D& config, const ParticleStore3D& store, std::size_t index) noexcept;

    // The share that a curve leaves of a value that eases down to 0 over the life.
    [[nodiscard]] static float easeDown(const std::optional<math::EasingCurve>& curve, float life) noexcept;

    // The frame of a particle among the regions of the texture, or no region without frames.
    [[nodiscard]] static math::Vec4 getFrame(const EmitterConfig3D& config, const ParticleStore3D& store, std::span<const math::Vec4> frames, std::size_t index) noexcept;

    // Cuts the frames of a configuration out of its texture, each one the corner and the size of its region from 0 to 1.
    static void cutFrames(const EmitterConfig3D& config, std::vector<math::Vec4>& frames);

    // Whether the particles draw from the farthest to the nearest to the viewer, which only surfaces that cover what lies behind them need.
    [[nodiscard]] static bool sorts(const EmitterConfig3D& config) noexcept;

    // The color at a share of the way through colors that lie evenly apart, or at their times.
    [[nodiscard]] static math::Color blend(std::span<const math::Color> colors, float share) noexcept;
    [[nodiscard]] static math::Color blend(std::span<const math::Color> colors, std::span<const float> times, float share) noexcept;

    // Throws `std::invalid_argument` unless the times are one for each color, from 0 to 1 and in growing order, or empty, which spreads the colors evenly.
    static void checkTimes(std::span<const float> times, std::size_t colors);

  private:
    [[nodiscard]] static bool covers(graphics3d::Material3D::Blend blend) noexcept;
    [[nodiscard]] static math::Color getColorAt(const EmitterConfig3D& config, float life) noexcept;
};

} // namespace haylen::particles3d
