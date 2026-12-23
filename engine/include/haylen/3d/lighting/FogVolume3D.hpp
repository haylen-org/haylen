#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::lighting3d {

// A volume of fog of a 3D world: a cloud with a place and a size, such as the smoke of a chimney, the steam over a pot, the dust of a cellar or the mist in a hollow, beside the `Fog3D` that fills the whole world. Where volumes overlap, their densities add up, and the fog of the world adds to them.
struct FogVolume3D {
    // The box of the size, or the ellipsoid that touches its faces from inside.
    enum class Shape : std::uint8_t {
        Box,
        Ellipsoid,
    };

    Shape shape = Shape::Box;

    // The middle of the volume in the world, its rotation, and its size in meters along its own axes.
    math::Vec3 position{};
    math::Quat rotation = math::Quat::identity();
    math::Vec3 size{4.0F, 4.0F, 4.0F};

    // The share of the light that each meter takes away where the volume is whole.
    float density = 0.2F;

    // The distance in meters from the faces inward over which the volume grows whole, at most to its middle. At 0 it ends at its faces.
    float fadeDistance = 1.0F;

    // The light that the volume gives by itself where it hides everything, the color times the intensity, and the share of it that comes from the environment around it, as `Fog3D` takes them.
    math::Color color = math::Color::fromHex(0xB8C4CFFF);
    float intensity = 1.0F;
    float environment = 0.0F;

    // The share of the light of the lights that the volume scatters, the color that it gives that light, and the side that the light goes on to, from the light onward above 0 and back to it below.
    float scattering = 0.0F;
    math::Color tint = math::Color::white();
    float anisotropy = 0.0F;

    // How much the density changes from place to place, 0 for an even volume and 1 for one with holes, the size of its puffs in meters, and the velocity that they drift at through the volume in meters per second along the axes of the world.
    float noise = 0.0F;
    float noiseSize = 1.0F;
    math::Vec3 noiseVelocity{};

    // The cameras that see the volume, those whose layers share a bit with its own.
    std::uint32_t layers = 0xFFFFFFFFU;

    bool visible = true;

    friend bool operator==(const FogVolume3D&, const FogVolume3D&) = default;

    // Returns the volume with its rotation at a length of 1. Throws `std::invalid_argument` with a sentence for a value that is not finite or out of its range.
    [[nodiscard]] static FogVolume3D check(const FogVolume3D& value);

    // Whether its puffs drift, so it looks different in every frame.
    [[nodiscard]] bool isMoving() const noexcept {
        return noise > 0.0F && noiseVelocity != math::Vec3{};
    }

    // The distance in meters from the middle past which the volume holds nothing.
    [[nodiscard]] float getReach() const noexcept {
        return shape == Shape::Box ? size.getLength() * 0.5F : std::max({size.x, size.y, size.z}) * 0.5F;
    }
};

} // namespace haylen::lighting3d

namespace haylen::core {

template <> struct EnumNames<haylen::lighting3d::FogVolume3D::Shape> : EnumTable<haylen::lighting3d::FogVolume3D::Shape> {
    static constexpr std::array<Entry, 2> kNames{{{"box", Value::Box}, {"ellipsoid", Value::Ellipsoid}}};
};

} // namespace haylen::core
