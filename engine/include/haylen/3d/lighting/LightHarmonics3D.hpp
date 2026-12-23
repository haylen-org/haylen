#pragma once

#include <array>
#include <cstddef>

#include "haylen/math/Vec3.hpp"

namespace haylen::lighting3d {

// The light that reaches a point from every side as the nine spherical harmonics of the first three bands of its radiance, in linear light. Nine colors hold the soft light of a room or a sky within a few percent, and two of them blend into the light between their points.
struct LightHarmonics3D {
    static constexpr std::size_t kCount = 9;

    // The scale of each harmonic of radiance that gives the harmonic of the illuminance that the radiance gives a surface: pi for the first, 2 pi / 3 for the three of the first order and pi / 4 for the five of the second.
    static constexpr std::array<float, kCount> kIlluminance{3.14159265F, 2.09439510F, 2.09439510F, 2.09439510F, 0.78539816F, 0.78539816F, 0.78539816F, 0.78539816F, 0.78539816F};

    // The colors of the harmonics, in the units of the light, in the order 1, y, z, x, xy, yz, 3z^2 - 1, xz and x^2 - y^2.
    std::array<math::Vec3, kCount> colors{};

    friend bool operator==(const LightHarmonics3D&, const LightHarmonics3D&) = default;

    // The values of the nine harmonics along a direction of length 1.
    [[nodiscard]] static std::array<float, kCount> getBasis(math::Vec3 direction) noexcept;

    // Adds light of a radiance, a color in linear light, that comes from a direction of length 1 over a solid angle in steradians.
    void addLight(math::Vec3 direction, math::Vec3 radiance, float solidAngle) noexcept;

    // The illuminance of a surface that faces a direction of length 1. No channel is below 0, where nine harmonics of a narrow light would swing under it.
    [[nodiscard]] math::Vec3 getIlluminance(math::Vec3 normal) const noexcept;

    // Adds the light of other harmonics times a share.
    void add(const LightHarmonics3D& other, float share) noexcept;

    [[nodiscard]] bool isFinite() const noexcept;
};

} // namespace haylen::lighting3d
