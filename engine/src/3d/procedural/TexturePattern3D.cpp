#include "haylen/3d/procedural/TexturePattern3D.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <limits>
#include <stdexcept>
#include <utility>

#include "3d/procedural/TextureNoise3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::procedural3d {

// Computes the layers at the middle of each texel. Every layer reads noise of cells of its own, which it draws from the generator before any thread starts.
class TexturePattern3D::Painter final {
  public:
    Painter(const Options& patternOptions, math::Random& random) : options(patternOptions), space(patternOptions.depth > 1 ? Space::Volume : Space::Plane), size{patternOptions.width, patternOptions.height, patternOptions.depth} {
        for (const Layer& layer : options.layers) {
            Noise& noise = noises.emplace_back();
            noise.octaves = countOctaves(layer);
            noise.tile = {.period = {layer.frequency[0], layer.frequency[1], layer.frequency[2]}, .offset = drawOffset(random)};
            noise.warp = {.period = noise.tile.period, .offset = drawOffset(random)};
        }
    }

    // How many cells of noise the layers read for one texel. Gradient noise reads the corners around a place, and scattered points stand in the cells beside it too.
    [[nodiscard]] std::uint64_t countCells() const noexcept {
        const std::uint64_t corners = space == Space::Plane ? 4 : 8;
        const std::uint64_t neighbors = space == Space::Plane ? 9 : 27;
        std::uint64_t cells = 0;
        for (std::size_t index = 0; index < noises.size(); ++index) {
            const Layer& layer = options.layers[index];
            const bool isScattered = layer.kind == Kind::Cells || layer.kind == Kind::Distance || layer.kind == Kind::Edges;
            cells += isScattered ? neighbors : corners * static_cast<std::uint64_t>(noises[index].octaves);
            cells += layer.warp != 0.0F ? corners : 0;
        }
        return cells;
    }

    void paintRow(int row, int slice, std::span<float> numbers) const noexcept {
        for (int column = 0; column < size[0]; ++column) {
            const Point place{toShare(column, 0), toShare(row, 1), toShare(slice, 2)};
            float number = 0.0F;
            for (std::size_t index = 0; index < noises.size(); ++index) {
                number = blend(options.layers[index], number, compute(options.layers[index], noises[index], place));
            }
            numbers[static_cast<std::size_t>(column)] = number;
        }
    }

  private:
    using Point = TextureNoise3D::Point;
    using Space = TextureNoise3D::Space;
    using Tile = TextureNoise3D::Tile;

    struct Noise {
        Tile tile{};
        Tile warp{};
        int octaves = 1;
    };

    static constexpr int kOffsets = 1 << 20;

    // Moves each octave off the corners of the cells of the ones before it, where every gradient noise is 0, and into cells of its own.
    static constexpr float kOctaveShift = 0.37F;
    static constexpr int kOctaveCells = 1 << 12;

    [[nodiscard]] static TextureNoise3D::Cell drawOffset(math::Random& random) noexcept {
        TextureNoise3D::Cell offset{};
        for (std::int32_t& axis : offset) {
            axis = random.range(0, kOffsets);
        }
        return offset;
    }

    [[nodiscard]] int countOctaves(const Layer& layer) const noexcept {
        if (layer.kind == Kind::Noise) {
            return 1;
        }

        int count = 1;
        while (count < layer.octaves && isVisible(layer, count)) {
            ++count;
        }
        return count;
    }

    [[nodiscard]] bool isVisible(const Layer& layer, int octave) const noexcept {
        for (std::size_t axis = 0; axis < static_cast<std::size_t>(space); ++axis) {
            if ((static_cast<std::int64_t>(layer.frequency[axis]) << octave) * 2 > size[axis]) {
                return false;
            }
        }
        return true;
    }

    [[nodiscard]] float toShare(int texel, std::size_t axis) const noexcept {
        return (static_cast<float>(texel) + 0.5F) / static_cast<float>(size[axis]);
    }

    [[nodiscard]] float compute(const Layer& layer, const Noise& noise, const Point& place) const noexcept {
        Point point{};
        for (std::size_t axis = 0; axis < point.size(); ++axis) {
            point[axis] = place[axis] * static_cast<float>(layer.frequency[axis]);
        }
        if (layer.warp != 0.0F) {
            const TextureNoise3D::Texel moved = TextureNoise3D::gradient(point, space, 3, noise.warp);
            for (std::size_t axis = 0; axis < static_cast<std::size_t>(space); ++axis) {
                point[axis] += layer.warp * moved[axis];
            }
        }

        switch (layer.kind) {
        case Kind::Noise:
        case Kind::Fractal:
        case Kind::Billow:
        case Kind::Ridged:
            return sumOctaves(layer, noise, point);
        case Kind::Cells:
            return TextureNoise3D::scatter(point, space, layer.jitter, TextureNoise3D::Scatter::Solid, 1, noise.tile)[0];
        case Kind::Distance:
            return TextureNoise3D::scatter(point, space, layer.jitter, TextureNoise3D::Scatter::Distance, 1, noise.tile)[0];
        case Kind::Edges:
            const TextureNoise3D::Texel distances = TextureNoise3D::scatter(point, space, layer.jitter, TextureNoise3D::Scatter::Distance, 2, noise.tile);
            return distances[1] - distances[0];
        }
        return 0.0F;
    }

    // Each octave has twice the cells of the one before, so it repeats at the same place.
    [[nodiscard]] float sumOctaves(const Layer& layer, const Noise& noise, Point point) const noexcept {
        Tile tile = noise.tile;
        float amplitude = 1.0F;
        float total = 0.0F;
        float sum = 0.0F;
        for (int octave = 0; octave < noise.octaves; ++octave) {
            sum += amplitude * fold(layer.kind, TextureNoise3D::gradient(point, space, 1, tile)[0]);
            total += amplitude;
            amplitude *= layer.gain;
            for (std::size_t axis = 0; axis < point.size(); ++axis) {
                point[axis] = point[axis] * 2.0F + kOctaveShift;
                tile.period[axis] *= 2;
                tile.offset[axis] += kOctaveCells;
            }
        }
        return sum / total;
    }

    [[nodiscard]] static float fold(Kind kind, float noise) noexcept {
        if (kind == Kind::Billow) {
            return std::abs(noise);
        }
        if (kind == Kind::Ridged) {
            const float ridge = 1.0F - std::abs(noise);
            return ridge * ridge;
        }
        return noise * 0.5F + 0.5F;
    }

    [[nodiscard]] static float blend(const Layer& layer, float under, float over) noexcept {
        float blended = over;
        switch (layer.blend) {
        case Blend::Add:
            return under + over * layer.amount;
        case Blend::Multiply:
            blended = under * over;
            break;
        case Blend::Minimum:
            blended = std::min(under, over);
            break;
        case Blend::Maximum:
            blended = std::max(under, over);
            break;
        }
        return under + (blended - under) * layer.amount;
    }

    const Options& options;
    Space space;
    std::array<int, 3> size;
    std::vector<Noise> noises;
};

TexturePattern3D TexturePattern3D::paint(const Options& options, math::Random& random, core::JobSystem& jobs) {
    checkSize(options.width, options.height, options.depth);
    if (options.layers.empty() || options.layers.size() > kMaxLayers) {
        throw std::invalid_argument(std::format("The pattern of a texture takes from 1 to {} layers, not {}.", kMaxLayers, options.layers.size()));
    }
    for (std::size_t layer = 0; layer < options.layers.size(); ++layer) {
        checkLayer(options.layers[layer], layer + 1);
    }

    const Painter painter(options, random);
    const auto columns = static_cast<std::size_t>(options.width);
    const auto rows = static_cast<std::size_t>(options.height) * static_cast<std::size_t>(options.depth);
    if (painter.countCells() * columns * rows > kMaxCells) {
        throw std::invalid_argument("The pattern of the texture takes too much work. Give it fewer texels, layers or octaves.");
    }

    std::vector<float> numbers(columns * rows);

    // clang-format off
    jobs.parallelFor(0, rows, 4, [&painter, &numbers, &options, columns](std::size_t first, std::size_t end) {
        for (std::size_t row = first; row < end; ++row) {
            painter.paintRow(static_cast<int>(row) % options.height, static_cast<int>(row) / options.height, std::span(numbers).subspan(row * columns, columns));
        }
    });
    // clang-format on

    TexturePattern3D pattern(options.width, options.height, options.depth, std::move(numbers), true);
    if (options.normalize) {
        pattern.normalize();
    }
    return pattern;
}

TexturePattern3D::TexturePattern3D(int patternWidth, int patternHeight, int patternDepth, std::vector<float> numbers, bool isRepeating) : width(patternWidth), height(patternHeight), depth(patternDepth), values(std::move(numbers)), repeating(isRepeating) {
    checkSize(width, height, depth);
    const std::size_t count = static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * static_cast<std::size_t>(depth);
    if (values.size() != count) {
        throw std::invalid_argument(std::format("The pattern of a texture of {} by {} by {} texels takes {} values, not {}.", width, height, depth, count, values.size()));
    }
    if (std::ranges::any_of(values, [](float value) { return !std::isfinite(value); })) {
        throw std::invalid_argument("The values of the pattern of a texture must be finite.");
    }
}

graphics::Image TexturePattern3D::toImage(const graphics::Gradient& colors, int slice) const {
    const std::span<const float> numbers = getSlice(slice);
    std::vector<std::uint8_t> pixels(numbers.size() * 4);
    color(numbers, colors, pixels);
    return {width, height, std::move(pixels)};
}

std::vector<std::uint8_t> TexturePattern3D::toPixels(const graphics::Gradient& colors) const {
    std::vector<std::uint8_t> pixels(values.size() * 4);
    color(values, colors, pixels);
    return pixels;
}

graphics::Image TexturePattern3D::toNormalMap(float relief, int slice) const {
    if (!std::isfinite(relief)) {
        throw std::invalid_argument("The height of the relief of a normal map must be finite.");
    }

    const std::span<const float> numbers = getSlice(slice);

    // The texel before and the one after a texel along a side, which are those of the other end of a texture that repeats.
    // clang-format off
    const auto findNeighbors = [this](int texel, int size) {
        const std::pair inside{std::max(texel - 1, 0), std::min(texel + 1, size - 1)};
        return repeating ? std::pair{(texel + size - 1) % size, (texel + 1) % size} : inside;
    };
    const auto read = [this, numbers](int column, int row) {
        return numbers[static_cast<std::size_t>(row) * static_cast<std::size_t>(width) + static_cast<std::size_t>(column)];
    };
    const auto toByte = [](float part) {
        return static_cast<std::uint8_t>(std::floor((part * 0.5F + 0.5F) * 255.0F + 0.5F));
    };
    // clang-format on

    const float scale = relief * static_cast<float>(width);
    std::vector<std::uint8_t> pixels;
    pixels.reserve(numbers.size() * 4);
    for (int row = 0; row < height; ++row) {
        const auto [above, below] = findNeighbors(row, height);
        const float rows = repeating ? 2.0F : static_cast<float>(std::max(below - above, 1));
        for (int column = 0; column < width; ++column) {
            const auto [left, right] = findNeighbors(column, width);
            const float columns = repeating ? 2.0F : static_cast<float>(std::max(right - left, 1));
            const float x = (read(left, row) - read(right, row)) / columns * scale;
            const float y = (read(column, below) - read(column, above)) / rows * scale;
            const float length = std::sqrt(x * x + y * y + 1.0F);
            pixels.insert(pixels.end(), {toByte(x / length), toByte(y / length), toByte(1.0F / length), 255});
        }
    }
    return {width, height, std::move(pixels)};
}

void TexturePattern3D::checkSize(int width, int height, int depth) {
    // clang-format off
    const auto isSide = [](int side) { return side >= 1 && side <= graphics::Image::kMaxSide; };
    // clang-format on
    if (!isSide(width) || !isSide(height) || !isSide(depth) || static_cast<std::uint64_t>(width) * static_cast<std::uint64_t>(height) * static_cast<std::uint64_t>(depth) > kMaxTexels) {
        throw std::invalid_argument(std::format("The pattern of a texture has sides from 1 to {} texels and at most {} texels together, not {} by {} by {}.", graphics::Image::kMaxSide, kMaxTexels, width, height, depth));
    }
}

void TexturePattern3D::checkLayer(const Layer& layer, std::size_t place) {
    if (std::ranges::any_of(layer.frequency, [](int frequency) { return frequency < 1 || frequency > kMaxFrequency; })) {
        throw std::invalid_argument(std::format("Layer {} of the texture needs a frequency of whole numbers from 1 to {}.", place, kMaxFrequency));
    }
    if (layer.octaves < 1 || layer.octaves > kMaxOctaves) {
        throw std::invalid_argument(std::format("Layer {} of the texture takes from 1 to {} octaves, not {}.", place, kMaxOctaves, layer.octaves));
    }
    if (!(layer.gain >= 0.0F && layer.gain <= 1.0F) || !(layer.jitter >= 0.0F && layer.jitter <= 1.0F)) {
        throw std::invalid_argument(std::format("The gain and the jitter of layer {} of the texture must be from 0 to 1.", place));
    }
    if (!(std::abs(layer.warp) <= static_cast<float>(kMaxFrequency)) || !std::isfinite(layer.amount)) {
        throw std::invalid_argument(std::format("The amount of layer {} of the texture must be finite, and its warp at most {} features.", place, kMaxFrequency));
    }
}

// A flat pattern becomes 0.
void TexturePattern3D::normalize() noexcept {
    const auto [least, most] = std::ranges::minmax(values);
    const float range = most - least;
    for (float& value : values) {
        value = range > 0.0F ? (value - least) / range : 0.0F;
    }
}

std::span<const float> TexturePattern3D::getSlice(int slice) const {
    if (slice < 0 || slice >= depth) {
        throw std::out_of_range(std::format("The pattern of the texture has {} slices, which count from 0, so it has no slice {}.", depth, slice));
    }

    const std::size_t count = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    return std::span(values).subspan(static_cast<std::size_t>(slice) * count, count);
}

void TexturePattern3D::color(std::span<const float> numbers, const graphics::Gradient& colors, std::span<std::uint8_t> pixels) noexcept {
    for (std::size_t texel = 0; texel < numbers.size(); ++texel) {
        const std::uint32_t packed = colors.getColor(numbers[texel]).toRgba8();
        for (std::size_t channel = 0; channel < 4; ++channel) {
            pixels[texel * 4 + channel] = static_cast<std::uint8_t>((packed >> (8U * channel)) & 0xFFU);
        }
    }
}

} // namespace haylen::procedural3d
