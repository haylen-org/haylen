#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace haylen::procedural3d {

// The noises of the nodes of a texture graph: gradient noise, its sum over octaves, the random value of each cell of a grid and the distances to scattered points. Every value comes from an integer hash of the cells around the point, so a graph paints the same pattern on every platform and in every renderer that follows the node library.
class TextureNoise3D final {
  public:
    // A point of the plane leaves its last number alone.
    using Point = std::array<float, 3>;
    using Texel = std::array<float, 4>;
    using Cell = std::array<std::int32_t, 3>;

    // Whether the noise fills a plane or a volume, by the count of the axes of its points.
    enum class Space : std::uint8_t {
        Plane = 2,
        Volume = 3,
    };

    struct Fractal {
        int octaves = 3;
        float lacunarity = 2.0F;
        float diminish = 0.5F;
    };

    // Repeats a noise along each axis after as many cells as its period, or never for a period of 0. The offset picks other cells, so each one gives another noise.
    struct Tile {
        Cell period;
        Cell offset;
    };

    // What the noise of scattered points gives: the distance to the nearest points, or the random value of the cell of the nearest one.
    enum class Scatter : std::uint8_t {
        Distance,
        Solid,
    };

    // One lane for each of the first lanes of the result, from 1 to 4.
    [[nodiscard]] static Texel gradient(const Point& point, Space space, std::size_t lanes, const Tile& tile = {}) noexcept;
    [[nodiscard]] static Texel fractal(const Point& point, Space space, const Fractal& shape, std::size_t lanes) noexcept;
    [[nodiscard]] static float cell(const Point& point, Space space, const Tile& tile = {}) noexcept;

    // From 1 to 3 lanes: the distances to as many of the nearest points, from the nearest one, or as many random values.
    [[nodiscard]] static Texel scatter(const Point& point, Space space, float jitter, Scatter result, std::size_t lanes, const Tile& tile = {}) noexcept;

  private:
    // The factors that bring the sums of the gradients of each space close to the range from -1 to 1.
    static constexpr float kPlaneScale = 0.6616F;
    static constexpr float kVolumeScale = 0.9820F;

    // The whole numbers that a float past this size cannot tell from their neighbors, whose noise is that of the cell 0.
    static constexpr float kLargestCell = 1073741824.0F;

    // The first three lanes read other bits of one hash, so the noise of several lanes costs little more than one.
    [[nodiscard]] static Texel sumGradients(const Point& point, Space space, std::size_t lanes, const Tile& tile) noexcept;
    [[nodiscard]] static float slope(std::uint32_t hash, const Point& offset, Space space) noexcept;
    [[nodiscard]] static Point move(const Point& point, const Point& offset) noexcept;
    [[nodiscard]] static Cell findCell(const Point& point) noexcept;
    [[nodiscard]] static Cell repeat(const Cell& cell, const Tile& tile) noexcept;
    [[nodiscard]] static std::uint32_t hashCell(const Cell& cell, Space space) noexcept;

    // The random value from 0 to 1 of a cell for one of three lanes.
    [[nodiscard]] static float randomize(const Cell& cell, Space space, std::uint32_t lane) noexcept;
    [[nodiscard]] static float toUnit(std::uint32_t bits) noexcept;

    template <std::size_t Count> [[nodiscard]] static std::uint32_t hash(const std::array<std::uint32_t, Count>& values) noexcept;
    static void mix(std::uint32_t& a, std::uint32_t& b, std::uint32_t& c) noexcept;
    [[nodiscard]] static std::uint32_t finish(std::uint32_t a, std::uint32_t b, std::uint32_t c) noexcept;
};

} // namespace haylen::procedural3d
