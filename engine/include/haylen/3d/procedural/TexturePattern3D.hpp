#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/Gradient.hpp"
#include "haylen/graphics/Image.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::math {
class Random;
}

namespace haylen::procedural3d {

// The pattern of a texture as one number for each texel, row by row from the top and slice by slice, such as the heights of a rock. `paint` sums layers of noise that repeat without a seam, and the images of the colors, the roughness and the normals of one surface all come from the same numbers. The same options and generator state always give the same pattern, to the bit on every platform.
class TexturePattern3D final {
  public:
    // Noise is one gradient noise, and the next three sum it over octaves: as it is, folded into round billows, or folded into sharp ridges. The others scatter one point in each cell: the random value of the cell of the nearest point, the distance to that point, and how much farther the second nearest one lies, which is 0 on the lines between two cells.
    enum class Kind : std::uint8_t {
        Noise,
        Fractal,
        Billow,
        Ridged,
        Cells,
        Distance,
        Edges,
    };

    enum class Blend : std::uint8_t {
        Add,
        Multiply,
        Minimum,
        Maximum,
    };

    // The frequency counts the features across the texture, down it and through its slices, in whole numbers so the pattern repeats. An octave finer than two texels adds nothing but specks, so the sum leaves it out. The jitter moves each point from the middle of its cell, and the warp moves every place by up to that many features, which bends the pattern into swirls. The amount scales the layer before it is added, and is the share that any other blend takes.
    struct Layer {
        Kind kind = Kind::Fractal;
        std::array<int, 3> frequency{4, 4, 4};
        int octaves = 6;
        float gain = 0.5F;
        float jitter = 1.0F;
        float warp = 0.0F;
        float amount = 1.0F;
        Blend blend = Blend::Add;
    };

    // A texture of more than one slice is a volume. A normalized pattern spreads its numbers from 0 to 1, whatever its layers give.
    struct Options {
        int width = 256;
        int height = 256;
        int depth = 1;
        std::vector<Layer> layers{Layer{}};
        bool normalize = true;
    };

    static constexpr std::size_t kMaxTexels = 16777216;
    static constexpr std::size_t kMaxLayers = 32;
    static constexpr int kMaxFrequency = 4096;
    static constexpr int kMaxOctaves = 16;

    // The most cells of noise that all layers read together, 4 for each octave and 9 for scattered points at a texel of a flat texture, which bounds the work to a few seconds on the threads of a desktop processor.
    static constexpr std::uint64_t kMaxCells = 1073741824;

    // Paints the rows on the threads of the jobs. Throws `std::invalid_argument` for a size of no texels, of a side past the one of an image or of more than `kMaxTexels`, for no layers or more than `kMaxLayers`, for a layer out of its range, and for layers that read more than `kMaxCells` cells of noise.
    [[nodiscard]] static TexturePattern3D paint(const Options& options, math::Random& random, core::JobSystem& jobs);

    // A pattern of numbers that something else made, such as the heights of a ground, which meet their other side at the edges when it repeats. Throws `std::invalid_argument` for a size that `paint` refuses, another count of numbers or one that is not finite.
    TexturePattern3D(int patternWidth, int patternHeight, int patternDepth, std::vector<float> numbers, bool isRepeating);

    [[nodiscard]] int getWidth() const noexcept {
        return width;
    }
    [[nodiscard]] int getHeight() const noexcept {
        return height;
    }
    [[nodiscard]] int getDepth() const noexcept {
        return depth;
    }
    [[nodiscard]] bool isRepeating() const noexcept {
        return repeating;
    }
    [[nodiscard]] std::span<const float> getValues() const noexcept {
        return values;
    }

    // The colors of the stops of a gradient at the numbers of one slice, from its first color at 0 to its last one at 1. Throws `std::out_of_range` for a slice that the pattern lacks.
    [[nodiscard]] graphics::Image toImage(const graphics::Gradient& colors, int slice = 0) const;

    // The same colors of every slice as the RGBA bytes that a volume texture takes.
    [[nodiscard]] std::vector<std::uint8_t> toPixels(const graphics::Gradient& colors) const;

    // The normals of one slice as a surface whose number 1 stands above the number 0 by that share of the width of the texture, with the red pointing right, the green up and the blue out of the surface. Throws `std::out_of_range` for a slice that the pattern lacks and `std::invalid_argument` for a relief that is not finite.
    [[nodiscard]] graphics::Image toNormalMap(float relief, int slice = 0) const;

  private:
    class Painter;

    static void checkSize(int width, int height, int depth);
    static void checkLayer(const Layer& layer, std::size_t place);
    void normalize() noexcept;
    [[nodiscard]] std::span<const float> getSlice(int slice) const;
    static void color(std::span<const float> numbers, const graphics::Gradient& colors, std::span<std::uint8_t> pixels) noexcept;

    int width = 0;
    int height = 0;
    int depth = 0;
    std::vector<float> values;
    bool repeating = false;
};

} // namespace haylen::procedural3d

namespace haylen::core {

template <> struct EnumNames<haylen::procedural3d::TexturePattern3D::Kind> : EnumTable<haylen::procedural3d::TexturePattern3D::Kind> {
    static constexpr std::array<Entry, 7> kNames{{{"noise", Value::Noise}, {"fractal", Value::Fractal}, {"billow", Value::Billow}, {"ridged", Value::Ridged}, {"cells", Value::Cells}, {"distance", Value::Distance}, {"edges", Value::Edges}}};
};

template <> struct EnumNames<haylen::procedural3d::TexturePattern3D::Blend> : EnumTable<haylen::procedural3d::TexturePattern3D::Blend> {
    static constexpr std::array<Entry, 4> kNames{{{"add", Value::Add}, {"multiply", Value::Multiply}, {"minimum", Value::Minimum}, {"maximum", Value::Maximum}}};
};

} // namespace haylen::core
