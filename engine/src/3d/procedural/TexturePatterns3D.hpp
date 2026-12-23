#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/math/Vec2.hpp"

namespace haylen::procedural3d {

// The shapes and the ramps that the nodes of a texture graph draw over texture coordinates. A shape covers a point with 1 and leaves the rest at 0.
class TexturePatterns3D final {
  public:
    using Color = std::array<float, 4>;
    using Shape = float (*)(math::Vec2 fromCenter, float radius) noexcept;

    // How a ramp goes from the color of one stop to the next one.
    enum class Interpolation : std::uint8_t {
        Linear,
        Smooth,
        Step,
    };

    // The way that a ramp runs: along `u`, around the middle, out of the middle in circles or in boxes.
    enum class Direction : std::uint8_t {
        Standard,
        Radial,
        Circular,
        Box,
    };

    struct Stop {
        float place = 0.0F;
        Color color{};
    };

    // The cells of a pattern: the coordinates scaled by the count of the cells and moved, with every second row half a cell aside when it is staggered.
    struct Tiling {
        math::Vec2 coordinates{};
        bool staggered = false;
    };

    [[nodiscard]] static float circle(math::Vec2 fromCenter, float radius) noexcept;
    [[nodiscard]] static float cloverleaf(math::Vec2 fromCenter, float radius) noexcept;
    [[nodiscard]] static float hexagon(math::Vec2 fromCenter, float radius) noexcept;
    [[nodiscard]] static float line(math::Vec2 point, float radius, math::Vec2 from, math::Vec2 to) noexcept;

    [[nodiscard]] static float grid(const Tiling& tiling, float thickness) noexcept;
    [[nodiscard]] static float crosshatch(const Tiling& tiling, float thickness) noexcept;

    // A shape in the middle of every cell, or staggered shapes whose rows stand as far apart as `rowHeight`.
    [[nodiscard]] static float tile(const Tiling& tiling, float size, Shape shape, float rowHeight) noexcept;

    // The distance of the rows of circles and hexagons that fill the plane, and of the rows of cloverleaves.
    static constexpr float kHexagonalRow = 0.866025F;
    static constexpr float kSquareRow = 0.5F;

    [[nodiscard]] static float measureRamp(math::Vec2 coordinates, Direction direction) noexcept;
    [[nodiscard]] static Color ramp(float place, std::span<const Stop> stops, Interpolation interpolation) noexcept;

    // One part of a ramp, which keeps the color before it up to its first stop.
    [[nodiscard]] static Color rampPart(float place, const Stop& first, const Stop& second, Interpolation interpolation, const Color& before) noexcept;

    // The rest of a division whose sign follows the divisor, as the nodes of a graph count it.
    [[nodiscard]] static float modulo(float value, float divisor) noexcept;

    // The share of the way from one edge to the other with soft ends, for edges in any order.
    [[nodiscard]] static float smoothstep(float value, float low, float high) noexcept;

  private:
    // The place of a point in its cell from -1 to 1, with the staggered rows of grids.
    [[nodiscard]] static math::Vec2 findPlace(const Tiling& tiling) noexcept;
};

} // namespace haylen::procedural3d
