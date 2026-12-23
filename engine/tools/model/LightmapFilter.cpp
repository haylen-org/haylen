#include "model/LightmapFilter.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <utility>

#include "haylen/math/Math.hpp"
#include "model/EncoderThreads.hpp"
#include "model/LightSampling.hpp"
#include "model/LightmapTexels.hpp"

namespace haylen::tools::model {

void LightmapFilter::smooth(LightmapRegion& region, unsigned threads) {
    LightmapRegion result = region;
    for (int index = 0; index < kPasses; ++index) {
        pass(region, result, 1 << index, threads);
        std::swap(region.light, result.light);
        std::swap(region.variance, result.variance);
        std::swap(region.directions, result.directions);
    }
}

void LightmapFilter::pass(const LightmapRegion& region, LightmapRegion& result, int step, unsigned threads) {
    std::atomic<int> next = 0;
    // clang-format off
    EncoderThreads::run(std::min(threads, static_cast<unsigned>(region.height)), [&](unsigned) {
        for (int row = next++; row < region.height; row = next++) {
            for (int column = 0; column < region.width; ++column) {
                filterTexel(region, result, step, column, row);
            }
        }
    });
    // clang-format on
}

void LightmapFilter::filterTexel(const LightmapRegion& region, LightmapRegion& result, int step, int column, int row) {
    static constexpr std::array<float, 3> kKernel{0.375F, 0.25F, 0.0625F};
    const auto width = static_cast<std::size_t>(region.width);
    const std::size_t texel = static_cast<std::size_t>(row) * width + static_cast<std::size_t>(column);
    if (region.counts[texel] == 0) {
        return;
    }

    const float luminance = LightSampling::getLuminance(region.light[texel]);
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

            const float difference = std::abs(LightSampling::getLuminance(region.light[other]) - luminance) * scale;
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

float LightmapFilter::getVariance(const LightmapRegion& region, int column, int row) noexcept {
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

void LightmapFilter::fill(LightmapRegion& region) {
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

// Each step grows the light by one texel around what the step before it held, so the order of the texels changes nothing. Inside a chart it goes on until the chart is full.
void LightmapFilter::grow(LightmapRegion& region, bool insideCharts) {
    std::vector<std::size_t> empty;
    for (std::size_t texel = 0; texel < region.light.size(); ++texel) {
        if (region.counts[texel] == 0 && (!insideCharts || region.charts[texel] != LightmapTexels::kNoChart)) {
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

bool LightmapFilter::growTexel(const LightmapRegion& region, std::span<const std::uint8_t> counts, bool insideCharts, std::size_t texel, Texel& grown) noexcept {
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

} // namespace haylen::tools::model
