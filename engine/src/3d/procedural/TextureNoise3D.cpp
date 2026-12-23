#include "3d/procedural/TextureNoise3D.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace haylen::procedural3d {

TextureNoise3D::Texel TextureNoise3D::gradient(const Point& point, Space space, std::size_t lanes, const Tile& tile) noexcept {
    Texel result = sumGradients(point, space, std::min<std::size_t>(lanes, 3), tile);
    if (lanes > 3) {
        result[3] = sumGradients(move(point, {19.0F, 73.0F, 29.0F}), space, 1, tile)[0];
    }

    return result;
}

// Two lanes read the noise at two places, while four lanes read three at one place and the last one at the other.
TextureNoise3D::Texel TextureNoise3D::fractal(const Point& point, Space space, const Fractal& shape, std::size_t lanes) noexcept {
    const std::size_t near = lanes == 2 ? 1 : std::min<std::size_t>(lanes, 3);
    const bool reachesFar = near < lanes;
    Point nearPoint = point;
    Point farPoint = move(point, {19.0F, 193.0F, 17.0F});
    Texel result{};
    float amplitude = 1.0F;
    for (int octave = 0; octave < shape.octaves; ++octave) {
        const Texel sum = sumGradients(nearPoint, space, near, {});
        for (std::size_t lane = 0; lane < near; ++lane) {
            result[lane] += amplitude * sum[lane];
        }

        if (reachesFar) {
            result[near] += amplitude * sumGradients(farPoint, space, 1, {})[0];
        }

        amplitude *= shape.diminish;
        for (std::size_t axis = 0; axis < nearPoint.size(); ++axis) {
            nearPoint[axis] *= shape.lacunarity;
            farPoint[axis] *= shape.lacunarity;
        }
    }

    return result;
}

float TextureNoise3D::cell(const Point& point, Space space, const Tile& tile) noexcept {
    return toUnit(hashCell(repeat(findCell(point), tile), space));
}

// The cell of the point and the cells around it hold one point each, which the jitter moves from the middle of its cell.
TextureNoise3D::Texel TextureNoise3D::scatter(const Point& point, Space space, float jitter, Scatter result, std::size_t lanes, const Tile& tile) noexcept {
    const auto axes = static_cast<std::size_t>(space);
    const Cell center = findCell(point);
    Point local{};
    for (std::size_t axis = 0; axis < axes; ++axis) {
        local[axis] = point[axis] - static_cast<float>(center[axis]);
    }

    // The distance that no cell reaches, squared.
    std::array<float, 3> nearest{1e6F, 1e6F, 1e6F};
    Point toNearest{};
    const std::uint32_t neighbors = space == Space::Plane ? 9 : 27;
    for (std::uint32_t neighbor = 0; neighbor < neighbors; ++neighbor) {
        // The last axis runs first.
        const std::array<std::int32_t, 3> digits{static_cast<std::int32_t>(neighbor / 9), static_cast<std::int32_t>(neighbor / 3 % 3), static_cast<std::int32_t>(neighbor % 3)};
        const std::size_t skipped = digits.size() - axes;
        std::array<std::int32_t, 3> step{};
        Cell around{};
        for (std::size_t axis = 0; axis < axes; ++axis) {
            step[axis] = digits[axis + skipped] - 1;
            around[axis] = center[axis] + step[axis];
        }

        around = repeat(around, tile);

        Point difference{};
        float distance = 0.0F;
        for (std::size_t axis = 0; axis < axes; ++axis) {
            const float offset = (randomize(around, space, static_cast<std::uint32_t>(axis)) - 0.5F) * jitter + 0.5F;
            difference[axis] = static_cast<float>(step[axis]) + offset - local[axis];
            distance += difference[axis] * difference[axis];
        }

        if (distance < nearest[0]) {
            nearest = {distance, nearest[0], nearest[1]};
            toNearest = difference;
        } else if (distance < nearest[1]) {
            nearest = {nearest[0], distance, nearest[1]};
        } else if (distance < nearest[2]) {
            nearest[2] = distance;
        }
    }

    Texel made{};
    if (result == Scatter::Distance) {
        for (std::size_t lane = 0; lane < lanes; ++lane) {
            made[lane] = std::sqrt(nearest[lane]);
        }

        return made;
    }

    const Point winner = move(point, toNearest);
    if (lanes == 1) {
        made[0] = cell(winner, space, tile);
        return made;
    }

    const Cell place = repeat(findCell(winner), tile);
    for (std::size_t lane = 0; lane < lanes; ++lane) {
        made[lane] = randomize(place, space, static_cast<std::uint32_t>(lane));
    }

    return made;
}

TextureNoise3D::Texel TextureNoise3D::sumGradients(const Point& point, Space space, std::size_t lanes, const Tile& tile) noexcept {
    const auto axes = static_cast<std::size_t>(space);
    const Cell first = findCell(point);
    Point local{};
    Point fade{};
    for (std::size_t axis = 0; axis < axes; ++axis) {
        const float t = point[axis] - static_cast<float>(first[axis]);
        local[axis] = t;
        fade[axis] = t * t * t * (t * (t * 6.0F - 15.0F) + 10.0F);
    }

    Texel sum{};
    const std::uint32_t corners = 1U << axes;
    for (std::uint32_t corner = 0; corner < corners; ++corner) {
        Cell place = first;
        Point offset = local;
        float weight = 1.0F;
        for (std::size_t axis = 0; axis < axes; ++axis) {
            const bool far = (corner >> axis & 1U) != 0U;
            place[axis] += far ? 1 : 0;
            offset[axis] -= far ? 1.0F : 0.0F;
            weight *= far ? fade[axis] : 1.0F - fade[axis];
        }

        const std::uint32_t bits = hashCell(repeat(place, tile), space);
        for (std::size_t lane = 0; lane < lanes; ++lane) {
            sum[lane] += weight * slope(bits >> 8U * lane, offset, space);
        }
    }

    const float scale = space == Space::Plane ? kPlaneScale : kVolumeScale;
    for (float& lane : sum) {
        lane *= scale;
    }

    return sum;
}

// The hash picks one of eight directions of the plane or one of the edges of a cube, and the slope is the way along it.
float TextureNoise3D::slope(std::uint32_t hash, const Point& offset, Space space) noexcept {
    const auto [x, y, z] = offset;
    float u = 0.0F;
    float v = 0.0F;
    if (space == Space::Plane) {
        const bool steep = (hash & 7U) >= 4U;
        u = steep ? y : x;
        v = 2.0F * (steep ? x : y);
    } else {
        const std::uint32_t edge = hash & 15U;
        u = edge < 8U ? x : y;
        const float other = edge == 12U || edge == 14U ? x : z;
        v = edge < 4U ? y : other;
    }

    return ((hash & 1U) != 0U ? -u : u) + ((hash & 2U) != 0U ? -v : v);
}

TextureNoise3D::Point TextureNoise3D::move(const Point& point, const Point& offset) noexcept {
    return {point[0] + offset[0], point[1] + offset[1], point[2] + offset[2]};
}

TextureNoise3D::Cell TextureNoise3D::findCell(const Point& point) noexcept {
    Cell cell{};
    for (std::size_t axis = 0; axis < cell.size(); ++axis) {
        const float floored = std::floor(point[axis]);
        cell[axis] = std::abs(floored) < kLargestCell ? static_cast<std::int32_t>(floored) : 0;
    }

    return cell;
}

TextureNoise3D::Cell TextureNoise3D::repeat(const Cell& cell, const Tile& tile) noexcept {
    Cell repeated = cell;
    for (std::size_t axis = 0; axis < cell.size(); ++axis) {
        if (tile.period[axis] > 0) {
            const std::int32_t rest = cell[axis] % tile.period[axis];
            repeated[axis] = rest < 0 ? rest + tile.period[axis] : rest;
        }
        repeated[axis] += tile.offset[axis];
    }

    return repeated;
}

std::uint32_t TextureNoise3D::hashCell(const Cell& cell, Space space) noexcept {
    const auto x = static_cast<std::uint32_t>(cell[0]);
    const auto y = static_cast<std::uint32_t>(cell[1]);
    return space == Space::Plane ? hash<2>({x, y}) : hash<3>({x, y, static_cast<std::uint32_t>(cell[2])});
}

float TextureNoise3D::randomize(const Cell& cell, Space space, std::uint32_t lane) noexcept {
    const auto x = static_cast<std::uint32_t>(cell[0]);
    const auto y = static_cast<std::uint32_t>(cell[1]);
    return toUnit(space == Space::Plane ? hash<3>({x, y, lane}) : hash<4>({x, y, static_cast<std::uint32_t>(cell[2]), lane}));
}

float TextureNoise3D::toUnit(std::uint32_t bits) noexcept {
    return static_cast<float>(bits) / static_cast<float>(std::numeric_limits<std::uint32_t>::max());
}

template <std::size_t Count> std::uint32_t TextureNoise3D::hash(const std::array<std::uint32_t, Count>& values) noexcept {
    static_assert(Count >= 2 && Count <= 4);
    const std::uint32_t seed = 0xDEADBEEFU + (static_cast<std::uint32_t>(Count) << 2U) + 13U;
    std::uint32_t a = seed + values[0];
    std::uint32_t b = seed + values[1];
    std::uint32_t c = seed;
    if constexpr (Count > 2) {
        c += values[2];
    }

    if constexpr (Count > 3) {
        mix(a, b, c);
        a += values[3];
    }

    return finish(a, b, c);
}

void TextureNoise3D::mix(std::uint32_t& a, std::uint32_t& b, std::uint32_t& c) noexcept {
    a = (a - c) ^ std::rotl(c, 4);
    c += b;
    b = (b - a) ^ std::rotl(a, 6);
    a += c;
    c = (c - b) ^ std::rotl(b, 8);
    b += a;
    a = (a - c) ^ std::rotl(c, 16);
    c += b;
    b = (b - a) ^ std::rotl(a, 19);
    a += c;
    c = (c - b) ^ std::rotl(b, 4);
    b += a;
}

std::uint32_t TextureNoise3D::finish(std::uint32_t a, std::uint32_t b, std::uint32_t c) noexcept {
    c = (c ^ b) - std::rotl(b, 14);
    a = (a ^ c) - std::rotl(c, 11);
    b = (b ^ a) - std::rotl(a, 25);
    c = (c ^ b) - std::rotl(b, 16);
    a = (a ^ c) - std::rotl(c, 4);
    b = (b ^ a) - std::rotl(a, 14);
    return (c ^ b) - std::rotl(b, 24);
}

} // namespace haylen::procedural3d
