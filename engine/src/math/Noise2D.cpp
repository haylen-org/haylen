#include "haylen/math/Noise2D.hpp"

#include <algorithm>
#include <cmath>
#include <span>

#include "haylen/math/Math.hpp"
#include "math/NoiseHelper.hpp"

namespace haylen::math {

Noise2D::Noise2D(std::uint64_t seed) noexcept : permutation(NoiseHelper::makePermutation(seed)) {}

float Noise2D::gradientDot(std::uint8_t cornerHash, float x, float y) noexcept {
    const auto& gradient = kGradients[cornerHash & 7U];
    return gradient[0] * x + gradient[1] * y;
}

std::uint8_t Noise2D::hash(int x, int y) const noexcept {
    const auto ix = static_cast<std::size_t>(x & 255);
    const auto iy = static_cast<std::size_t>(y & 255);
    return permutation[permutation[ix] + iy];
}

float Noise2D::perlin(float x, float y) const noexcept {
    const float floorX = std::floor(x);
    const float floorY = std::floor(y);
    const int cellX = NoiseHelper::cellOf(floorX);
    const int cellY = NoiseHelper::cellOf(floorY);
    const float localX = x - floorX;
    const float localY = y - floorY;

    const float n00 = gradientDot(hash(cellX, cellY), localX, localY);
    const float n10 = gradientDot(hash(cellX + 1, cellY), localX - 1.0F, localY);
    const float n01 = gradientDot(hash(cellX, cellY + 1), localX, localY - 1.0F);
    const float n11 = gradientDot(hash(cellX + 1, cellY + 1), localX - 1.0F, localY - 1.0F);

    const float u = NoiseHelper::fade(localX);
    const float v = NoiseHelper::fade(localY);
    return Math::lerp(Math::lerp(n00, n10, u), Math::lerp(n01, n11, u), v) * 1.41421356F;
}

// The triangles of the noise are the cells of a skewed grid, so a way skews into the whole cells it crossed, which the hash of the corners takes, and a share of one cell, which goes back into the plane.
Noise2D::Slide Noise2D::slide(double x, double y) noexcept {
    constexpr double kPeriod = 256.0;
    constexpr double kSkew = 0.36602540378443864676;
    constexpr double kUnskew = 0.21132486540518711775;

    const double skew = (x + y) * kSkew;
    const double column = std::floor(x + skew);
    const double row = std::floor(y + skew);
    const double shareX = x + skew - column;
    const double shareY = y + skew - row;
    const double unskew = (shareX + shareY) * kUnskew;
    const Vec2 rest{static_cast<float>(shareX - unskew), static_cast<float>(shareY - unskew)};

    // A way that is not finite leaves a rest that is not a number, and so is its noise.
    if (!std::isfinite(column) || !std::isfinite(row)) {
        return {.rest = rest};
    }

    return {.rest = rest, .column = static_cast<int>(std::fmod(column, kPeriod)), .row = static_cast<int>(std::fmod(row, kPeriod))};
}

float Noise2D::simplex(float x, float y) const noexcept {
    return simplex(x, y, Slide{});
}

float Noise2D::simplex(float pointX, float pointY, const Slide& way) const noexcept {
    constexpr float kSkew = 0.36602540378F;
    constexpr float kUnskew = 0.21132486540F;

    const float x = pointX + way.rest.x;
    const float y = pointY + way.rest.y;
    const float skew = (x + y) * kSkew;
    const float floorI = std::floor(x + skew);
    const float floorJ = std::floor(y + skew);
    const int i = NoiseHelper::cellOf(floorI);
    const int j = NoiseHelper::cellOf(floorJ);
    const float unskew = (floorI + floorJ) * kUnskew;
    const float x0 = x - (floorI - unskew);
    const float y0 = y - (floorJ - unskew);

    const int i1 = x0 > y0 ? 1 : 0;
    const int j1 = x0 > y0 ? 0 : 1;
    const float x1 = x0 - static_cast<float>(i1) + kUnskew;
    const float y1 = y0 - static_cast<float>(j1) + kUnskew;
    const float x2 = x0 - 1.0F + 2.0F * kUnskew;
    const float y2 = y0 - 1.0F + 2.0F * kUnskew;

    // clang-format off
    const auto corner = [](std::uint8_t cornerHash, float cx, float cy) {
        const float falloff = 0.5F - cx * cx - cy * cy;
        if (falloff <= 0.0F) {
            return 0.0F;
        }

        const float squared = falloff * falloff;
        return squared * squared * gradientDot(cornerHash, cx, cy);
    };
    // clang-format on

    const int column = i + way.column;
    const int row = j + way.row;
    const float total = corner(hash(column, row), x0, y0) + corner(hash(column + i1, row + j1), x1, y1) + corner(hash(column + 1, row + 1), x2, y2);
    return std::clamp(total * 70.0F, -1.0F, 1.0F);
}

template <typename Octave> float Noise2D::sumOctaves(int octaves, float lacunarity, float gain, Octave&& octaveAt) noexcept {
    float sum = 0.0F;
    float amplitude = 1.0F;
    float frequency = 1.0F;
    float normalization = 0.0F;

    for (int octave = 0; octave < octaves; ++octave) {
        sum += octaveAt(frequency) * amplitude;
        normalization += amplitude;
        amplitude *= gain;
        frequency *= lacunarity;
    }

    return normalization > 0.0F ? sum / normalization : 0.0F;
}

float Noise2D::fractal(float x, float y, int octaves, float lacunarity, float gain) const noexcept {
    return sumOctaves(octaves, lacunarity, gain, [this, x, y](float frequency) { return simplex(x * frequency, y * frequency); });
}

// Every octave slides over the way at its own frequency.
float Noise2D::slidingFractal(float x, float y, double wayX, double wayY, int octaves, float lacunarity, float gain) const noexcept {
    return sumOctaves(octaves, lacunarity, gain, [this, x, y, wayX, wayY](float frequency) { return simplex(x * frequency, y * frequency, slide(wayX * frequency, wayY * frequency)); });
}

Noise2D::Cellular Noise2D::worley(float x, float y) const noexcept {
    const float floorX = std::floor(x);
    const float floorY = std::floor(y);
    const int cellX = NoiseHelper::cellOf(floorX);
    const int cellY = NoiseHelper::cellOf(floorY);

    Cellular result{.nearest = 1e9F, .second = 1e9F};
    for (int offsetY = -1; offsetY <= 1; ++offsetY) {
        for (int offsetX = -1; offsetX <= 1; ++offsetX) {
            const int column = cellX + offsetX;
            const int row = cellY + offsetY;
            const std::uint8_t first = hash(column, row);
            const std::uint8_t second = hash(column + 101, row + 57);
            const float featureX = floorX + static_cast<float>(offsetX) + (static_cast<float>(first) + 0.5F) / 256.0F;
            const float featureY = floorY + static_cast<float>(offsetY) + (static_cast<float>(second) + 0.5F) / 256.0F;
            const float distance = Vec2{featureX - x, featureY - y}.getLength();

            if (distance < result.nearest) {
                result.second = result.nearest;
                result.nearest = distance;
                result.cell = static_cast<float>(first * 256 + second) / 65536.0F;
            } else if (distance < result.second) {
                result.second = distance;
            }
        }
    }

    return result;
}

float Noise2D::sample(Kind kind, float x, float y, int octaves, float lacunarity, float gain) const noexcept {
    switch (kind) {
    case Kind::Perlin:
        return perlin(x, y);
    case Kind::Simplex:
        return simplex(x, y);
    case Kind::Worley:
        return worley(x, y).nearest;
    case Kind::Fractal:
        break;
    }
    return fractal(x, y, octaves, lacunarity, gain);
}

void Noise2D::sampleRows(const Grid& grid, std::size_t firstRow, std::size_t lastRow, std::span<float> values) const noexcept {
    for (std::size_t row = firstRow; row < lastRow; ++row) {
        const float y = grid.origin.y + grid.step.y * static_cast<float>(row);
        float* line = values.data() + row * grid.columns;
        for (std::size_t column = 0; column < grid.columns; ++column) {
            line[column] = sample(grid.kind, grid.origin.x + grid.step.x * static_cast<float>(column), y, grid.octaves, grid.lacunarity, grid.gain);
        }
    }
}

Vec2 Noise2D::warp(float x, float y, float amplitude, float frequency, int octaves) const noexcept {
    const float sampleX = x * frequency;
    const float sampleY = y * frequency;
    const float offsetX = fractal(sampleX + 5.2F, sampleY + 1.3F, octaves);
    const float offsetY = fractal(sampleX + 1.7F, sampleY + 9.2F, octaves);
    return {x + offsetX * amplitude, y + offsetY * amplitude};
}

} // namespace haylen::math
