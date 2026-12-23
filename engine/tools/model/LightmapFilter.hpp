#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"
#include "model/LightmapRegion.hpp"

namespace haylen::tools::model {

// Finishes the light of a region of a lightmap on the processor. It takes the noise that the samples left out with a filter that widens over three passes and blends only texels of one chart whose normals and light agree, by as much as the variance of their light says that noise tells them apart, so no light crosses the edge of a chart, a crease or a shadow. Then it fills the texels whose light does not count from those around them.
class LightmapFilter final {
  public:
    LightmapFilter() = delete;

    // Runs on that many threads, which change nothing of the light.
    static void smooth(LightmapRegion& region, unsigned threads);

    // Gives each texel whose light does not count the mean of its neighbors that count, first inside its chart and then past the edges of the charts, and the mean of the whole region where neither reaches.
    static void fill(LightmapRegion& region);

  private:
    // What a texel holds of the light.
    struct Texel {
        math::Vec3 light{};
        math::Vec4 directions{};
        math::Vec4 mask{};
    };

    static constexpr int kPasses = 3;

    // How many standard deviations of the noise two texels may lie apart before the filter tells them apart.
    static constexpr float kSpread = 4.0F;

    // The texels past the charts that the filter of a sampler and the levels of the texture read.
    static constexpr int kBorder = 8;

    static void pass(const LightmapRegion& region, LightmapRegion& result, int step, unsigned threads);
    static void filterTexel(const LightmapRegion& region, LightmapRegion& result, int step, int column, int row);

    // The variance around a texel, since that of one texel is noise itself.
    [[nodiscard]] static float getVariance(const LightmapRegion& region, int column, int row) noexcept;
    static void grow(LightmapRegion& region, bool insideCharts);
    [[nodiscard]] static bool growTexel(const LightmapRegion& region, std::span<const std::uint8_t> counts, bool insideCharts, std::size_t texel, Texel& grown) noexcept;
};

} // namespace haylen::tools::model
