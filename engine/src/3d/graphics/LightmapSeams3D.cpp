#include "3d/graphics/LightmapSeams3D.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace haylen::graphics3d {

// A bake writes the texels whose middle a triangle covers, so those hold light and the others wait for their neighbors.
std::vector<std::uint8_t> LightmapSeams3D::cover(const MeshData3D& mesh, std::span<const std::uint32_t> corners, const MeshTools3D::Lightmap& lightmap) {
    const math::Vec2 size{static_cast<float>(lightmap.width), static_cast<float>(lightmap.height)};
    std::vector<std::uint8_t> covered(static_cast<std::size_t>(lightmap.width) * static_cast<std::size_t>(lightmap.height), 0);
    for (std::size_t corner = 0; corner + 2 < corners.size(); corner += 3) {
        const math::Vec2 a = mesh.uv1[corners[corner]] * size;
        const math::Vec2 b = mesh.uv1[corners[corner + 1]] * size;
        const math::Vec2 c = mesh.uv1[corners[corner + 2]] * size;
        const float area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
        if (area == 0.0F) {
            continue;
        }

        const int left = static_cast<int>(std::clamp(std::floor(std::min({a.x, b.x, c.x})), 0.0F, size.x));
        const int right = static_cast<int>(std::clamp(std::ceil(std::max({a.x, b.x, c.x})), 0.0F, size.x));
        const int top = static_cast<int>(std::clamp(std::floor(std::min({a.y, b.y, c.y})), 0.0F, size.y));
        const int bottom = static_cast<int>(std::clamp(std::ceil(std::max({a.y, b.y, c.y})), 0.0F, size.y));
        for (int y = top; y < bottom; ++y) {
            for (int x = left; x < right; ++x) {
                const math::Vec2 middle{static_cast<float>(x) + 0.5F, static_cast<float>(y) + 0.5F};
                const float u = ((b.x - middle.x) * (c.y - middle.y) - (b.y - middle.y) * (c.x - middle.x)) / area;
                const float v = ((c.x - middle.x) * (a.y - middle.y) - (c.y - middle.y) * (a.x - middle.x)) / area;
                if (u >= 0.0F && v >= 0.0F && u + v <= 1.0F) {
                    covered[static_cast<std::size_t>(y) * static_cast<std::size_t>(lightmap.width) + static_cast<std::size_t>(x)] = 1;
                }
            }
        }
    }

    return covered;
}

// Returns the empty texels that touch one of the texels on a side or a corner, each once.
std::vector<std::uint32_t> LightmapSeams3D::findRing(const std::vector<std::uint8_t>& filled, std::span<const std::uint32_t> from, int width, int height) {
    std::vector<std::uint32_t> ring;
    for (const std::uint32_t texel : from) {
        const int column = static_cast<int>(texel) % width;
        const int row = static_cast<int>(texel) / width;
        for (int y = std::max(row - 1, 0); y <= std::min(row + 1, height - 1); ++y) {
            for (int x = std::max(column - 1, 0); x <= std::min(column + 1, width - 1); ++x) {
                const auto neighbor = static_cast<std::uint32_t>(y * width + x);
                if (filled[neighbor] == 0) {
                    ring.push_back(neighbor);
                }
            }
        }
    }

    std::ranges::sort(ring);
    const auto repeated = std::ranges::unique(ring);
    ring.erase(repeated.begin(), repeated.end());
    return ring;
}

void LightmapSeams3D::fillTexel(std::uint32_t texel, const std::vector<std::uint8_t>& filled, const MeshTools3D::Lightmap& lightmap, std::span<float> value) {
    const int column = static_cast<int>(texel) % lightmap.width;
    const int row = static_cast<int>(texel) / lightmap.width;
    float count = 0.0F;
    for (int y = std::max(row - 1, 0); y <= std::min(row + 1, lightmap.height - 1); ++y) {
        for (int x = std::max(column - 1, 0); x <= std::min(column + 1, lightmap.width - 1); ++x) {
            const auto neighbor = static_cast<std::size_t>(y * lightmap.width + x);
            if (filled[neighbor] == 0) {
                continue;
            }

            count += 1.0F;
            for (std::size_t channel = 0; channel < value.size(); ++channel) {
                value[channel] += lightmap.texels[neighbor * 4 + channel];
            }
        }
    }

    for (float& channel : value) {
        channel /= count;
    }
}

void LightmapSeams3D::dilate(const MeshData3D& mesh, std::span<const std::uint32_t> corners, const MeshTools3D::Lightmap& lightmap, int distance) {
    std::vector<std::uint8_t> filled = cover(mesh, corners, lightmap);
    std::vector<std::uint32_t> edge;
    for (std::uint32_t texel = 0; texel < filled.size(); ++texel) {
        if (filled[texel] != 0) {
            edge.push_back(texel);
        }
    }

    for (int step = 0; step < distance && !edge.empty(); ++step) {
        edge = findRing(filled, edge, lightmap.width, lightmap.height);
        for (const std::uint32_t texel : edge) {
            std::array<float, 4> value{};
            fillTexel(texel, filled, lightmap, value);
            std::ranges::copy(value, lightmap.texels.begin() + static_cast<std::ptrdiff_t>(texel) * 4);
        }

        // The texels of a ring count as filled only once the whole ring is, so no texel leans toward the side that filled first.
        for (const std::uint32_t texel : edge) {
            filled[texel] = 1;
        }
    }
}

math::Vec2 LightmapSeams3D::clamp(math::Vec2 coordinates) noexcept {
    return {std::clamp(coordinates.x, 0.0F, 1.0F), std::clamp(coordinates.y, 0.0F, 1.0F)};
}

LightmapSeams3D::Footprint LightmapSeams3D::sample(math::Vec2 coordinates, const MeshTools3D::Lightmap& lightmap) noexcept {
    const float x = std::clamp(coordinates.x * static_cast<float>(lightmap.width) - 0.5F, 0.0F, static_cast<float>(lightmap.width - 1));
    const float y = std::clamp(coordinates.y * static_cast<float>(lightmap.height) - 0.5F, 0.0F, static_cast<float>(lightmap.height - 1));
    const int left = static_cast<int>(x);
    const int top = static_cast<int>(y);
    const int right = std::min(left + 1, lightmap.width - 1);
    const int bottom = std::min(top + 1, lightmap.height - 1);
    const float across = x - static_cast<float>(left);
    const float down = y - static_cast<float>(top);
    return {
        .texels = {static_cast<std::uint32_t>(top * lightmap.width + left), static_cast<std::uint32_t>(top * lightmap.width + right), static_cast<std::uint32_t>(bottom * lightmap.width + left), static_cast<std::uint32_t>(bottom * lightmap.width + right)},
        .shares = {(1.0F - across) * (1.0F - down), across * (1.0F - down), (1.0F - across) * down, across * down},
    };
}

// Shares the difference between the two samples of a point among their texels, by the share that each sample takes of them, which is the least change that makes both samples equal.
void LightmapSeams3D::pull(const Pair& pair, std::span<float> texels) noexcept {
    for (std::size_t channel = 0; channel < 4; ++channel) {
        float difference = 0.0F;
        for (std::size_t place = 0; place < 4; ++place) {
            difference += pair.first.shares[place] * texels[pair.first.texels[place] * std::size_t{4} + channel];
            difference -= pair.second.shares[place] * texels[pair.second.texels[place] * std::size_t{4} + channel];
        }

        const float step = difference / pair.weight;
        for (std::size_t place = 0; place < 4; ++place) {
            texels[pair.first.texels[place] * std::size_t{4} + channel] -= step * pair.first.shares[place];
            texels[pair.second.texels[place] * std::size_t{4} + channel] += step * pair.second.shares[place];
        }
    }
}

void LightmapSeams3D::stitch(std::span<const Seam> seams, const MeshTools3D::Lightmap& lightmap, int iterations) {
    const math::Vec2 size{static_cast<float>(lightmap.width), static_cast<float>(lightmap.height)};
    std::vector<Pair> pairs;
    for (const Seam& seam : seams) {
        // A sampler reads the edge of the lightmap for every place past it, so the ends of a seam hold to the lightmap.
        const std::array<math::Vec2, 2> first{clamp(seam.first[0]), clamp(seam.first[1])};
        const std::array<math::Vec2, 2> second{clamp(seam.second[0]), clamp(seam.second[1])};

        // Two points for each texel that the longer side crosses reach every texel that a sampler reads along the seam.
        const float length = std::max(((first[1] - first[0]) * size).getLength(), ((second[1] - second[0]) * size).getLength());
        const int steps = std::max(static_cast<int>(std::ceil(length * 2.0F)), 1);
        for (int step = 0; step <= steps; ++step) {
            const float t = static_cast<float>(step) / static_cast<float>(steps);
            Pair pair{.first = sample(math::Vec2::lerp(first[0], first[1], t), lightmap), .second = sample(math::Vec2::lerp(second[0], second[1], t), lightmap)};
            pair.weight = std::inner_product(pair.first.shares.begin(), pair.first.shares.end(), pair.first.shares.begin(), 0.0F) + std::inner_product(pair.second.shares.begin(), pair.second.shares.end(), pair.second.shares.begin(), 0.0F);
            pairs.push_back(pair);
        }
    }

    for (int iteration = 0; iteration < iterations; ++iteration) {
        for (const Pair& pair : pairs) {
            pull(pair, lightmap.texels);
        }
    }
}

} // namespace haylen::graphics3d
