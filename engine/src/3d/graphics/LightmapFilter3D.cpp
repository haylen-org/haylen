#include "3d/graphics/LightmapFilter3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

#include "3d/graphics/LightmapTexels3D.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::graphics3d {

void LightmapFilter3D::finish(LightmapRegion3D& region, RowRunner run) {
    smooth(region, run);
    fill(region);
}

void LightmapFilter3D::finish(const MeshData3D& mesh, LightmapRegion3D& region, RowRunner run) {
    finish(region, run);
    stitch(mesh, region);
}

void LightmapFilter3D::smooth(LightmapRegion3D& region, RowRunner run) {
    LightmapRegion3D result = region;
    for (int index = 0; index < kPasses; ++index) {
        pass(region, result, 1 << index, run);
        std::swap(region.light, result.light);
        std::swap(region.variance, result.variance);
        std::swap(region.directions, result.directions);
    }
}

void LightmapFilter3D::pass(const LightmapRegion3D& region, LightmapRegion3D& result, int step, RowRunner run) {
    // clang-format off
    run(region.height, [&](int row) {
        for (int column = 0; column < region.width; ++column) {
            filterTexel(region, result, step, column, row);
        }
    });
    // clang-format on
}

void LightmapFilter3D::filterTexel(const LightmapRegion3D& region, LightmapRegion3D& result, int step, int column, int row) {
    static constexpr std::array<float, 3> kKernel{0.375F, 0.25F, 0.0625F};
    const auto width = static_cast<std::size_t>(region.width);
    const std::size_t texel = static_cast<std::size_t>(row) * width + static_cast<std::size_t>(column);
    if (region.counts[texel] == 0) {
        return;
    }

    const float luminance = getLuminance(region.light[texel]);
    const float scale = 1.0F / (kSpread * std::sqrt(getVariance(region, column, row)) + 1.0e-6F + luminance * 1.0e-4F);
    const bool directional = !region.directions.empty();
    math::Vec3 light;
    math::Vec4 directions;
    float variance = 0.0F;
    float whole = 0.0F;
    for (int down = -2; down <= 2; ++down) {
        for (int across = -2; across <= 2; ++across) {
            const int x = column + across * step;
            const int y = row + down * step;
            if (x < 0 || y < 0 || x >= region.width || y >= region.height) {
                continue;
            }

            const std::size_t other = static_cast<std::size_t>(y) * width + static_cast<std::size_t>(x);
            if (region.counts[other] == 0 || region.charts[other] != region.charts[texel]) {
                continue;
            }

            // The cosine to its 64th power.
            float agreement = std::max(math::Vec3::dot(region.normals[texel], region.normals[other]), 0.0F);
            for (int square = 0; square < 6; ++square) {
                agreement *= agreement;
            }

            const float difference = std::abs(getLuminance(region.light[other]) - luminance) * scale;
            const float weight = kKernel[static_cast<std::size_t>(std::abs(across))] * kKernel[static_cast<std::size_t>(std::abs(down))] * agreement * math::Math::exp(-difference);
            light = light + region.light[other] * weight;
            directions += directional ? region.directions[other] * weight : math::Vec4{};
            variance += region.variance[other] * weight * weight;
            whole += weight;
        }
    }

    result.light[texel] = light / whole;
    if (directional) {
        result.directions[texel] = directions / whole;
    }

    result.variance[texel] = variance / (whole * whole);
}

float LightmapFilter3D::getVariance(const LightmapRegion3D& region, int column, int row) noexcept {
    const auto width = static_cast<std::size_t>(region.width);
    const std::uint32_t chart = region.charts[static_cast<std::size_t>(row) * width + static_cast<std::size_t>(column)];
    float variance = 0.0F;
    float whole = 0.0F;
    for (int y = std::max(row - 1, 0); y <= std::min(row + 1, region.height - 1); ++y) {
        for (int x = std::max(column - 1, 0); x <= std::min(column + 1, region.width - 1); ++x) {
            const std::size_t other = static_cast<std::size_t>(y) * width + static_cast<std::size_t>(x);
            if (region.counts[other] != 0 && region.charts[other] == chart) {
                variance += region.variance[other];
                whole += 1.0F;
            }
        }
    }

    return variance / whole;
}

float LightmapFilter3D::getLuminance(math::Vec3 light) noexcept {
    return math::Vec3::dot(light, {0.2126F, 0.7152F, 0.0722F});
}

void LightmapFilter3D::fill(LightmapRegion3D& region) {
    math::Vec3 sum;
    float count = 0.0F;
    for (std::size_t texel = 0; texel < region.light.size(); ++texel) {
        if (region.counts[texel] != 0) {
            sum = sum + region.light[texel];
            count += 1.0F;
        }
    }

    const math::Vec3 mean = count > 0.0F ? sum / count : math::Vec3{};
    grow(region, true);
    grow(region, false);
    for (std::size_t texel = 0; texel < region.light.size(); ++texel) {
        if (region.counts[texel] == 0) {
            region.light[texel] = mean;
        }
    }
}

// A stitch pulls the texels beside a seam by either sign, and no light is less than none.
void LightmapFilter3D::stitch(const MeshData3D& mesh, LightmapRegion3D& region) {
    std::vector<float> texels;
    texels.reserve(region.light.size() * 4);
    for (const math::Vec3& light : region.light) {
        texels.insert(texels.end(), {light.x, light.y, light.z, 1.0F});
    }

    MeshTools3D::stitchLightmap(mesh, {.width = region.width, .height = region.height, .texels = texels}, {});
    for (std::size_t texel = 0; texel < region.light.size(); ++texel) {
        region.light[texel] = {std::max(texels[texel * 4], 0.0F), std::max(texels[texel * 4 + 1], 0.0F), std::max(texels[texel * 4 + 2], 0.0F)};
    }
}

// Each step grows the light by one texel around what the step before it held, so the order of the texels changes nothing. Inside a chart it goes on until the chart is full.
void LightmapFilter3D::grow(LightmapRegion3D& region, bool insideCharts) {
    std::vector<std::size_t> empty;
    for (std::size_t texel = 0; texel < region.light.size(); ++texel) {
        if (region.counts[texel] == 0 && (!insideCharts || region.charts[texel] != LightmapTexels3D::kNoChart)) {
            empty.push_back(texel);
        }
    }

    for (int step = 0; !empty.empty() && (insideCharts || step < kBorder); ++step) {
        const std::vector<std::uint8_t> counts = region.counts;
        std::vector<std::pair<std::size_t, Texel>> grown;
        for (const std::size_t texel : empty) {
            Texel result;
            if (growTexel(region, counts, insideCharts, texel, result)) {
                grown.emplace_back(texel, result);
            }
        }

        if (grown.empty()) {
            return;
        }

        for (const auto& [texel, result] : grown) {
            region.light[texel] = result.light;
            region.counts[texel] = 1;
            if (!region.directions.empty()) {
                region.directions[texel] = result.directions;
            }

            if (!region.masks.empty()) {
                region.masks[texel] = result.mask;
            }
        }

        std::erase_if(empty, [&region](std::size_t texel) { return region.counts[texel] != 0; });
    }
}

bool LightmapFilter3D::growTexel(const LightmapRegion3D& region, std::span<const std::uint8_t> counts, bool insideCharts, std::size_t texel, Texel& grown) noexcept {
    const auto width = static_cast<std::size_t>(region.width);
    const int column = static_cast<int>(texel % width);
    const int row = static_cast<int>(texel / width);
    float whole = 0.0F;
    for (int y = std::max(row - 1, 0); y <= std::min(row + 1, region.height - 1); ++y) {
        for (int x = std::max(column - 1, 0); x <= std::min(column + 1, region.width - 1); ++x) {
            const std::size_t other = static_cast<std::size_t>(y) * width + static_cast<std::size_t>(x);
            if (counts[other] != 0 && (!insideCharts || region.charts[other] == region.charts[texel])) {
                grown.light = grown.light + region.light[other];
                grown.directions += region.directions.empty() ? math::Vec4{} : region.directions[other];
                grown.mask += region.masks.empty() ? math::Vec4{} : region.masks[other];
                whole += 1.0F;
            }
        }
    }

    if (whole <= 0.0F) {
        return false;
    }

    grown = {.light = grown.light / whole, .directions = grown.directions / whole, .mask = grown.mask / whole};
    return true;
}

} // namespace haylen::graphics3d
