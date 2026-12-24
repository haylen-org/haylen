#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "3d/graphics/LightmapRegion3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// Finishes the light of a region of a lightmap on the processor. It takes the noise that the samples left out with a filter that widens over three passes and blends only texels of one chart whose normals and light agree, by as much as the variance of their light says that noise tells them apart, so no light crosses the edge of a chart, a crease or a shadow. Then it fills the texels whose light does not count from those around them and joins the light of both sides of every edge that the charts cut.
class LightmapFilter3D final {
  public:
    LightmapFilter3D() = delete;

    using RowFunction = core::FunctionRef<void(int row)>;

    // Calls a function for each of so many rows, from as many threads as it likes, which change nothing of the light, and returns once every row ended.
    using RowRunner = core::FunctionRef<void(int rows, RowFunction row)>;

    // Finishes a region that no chart cuts, such as the picture that a face of a reflection probe holds, which has no edges to join.
    static void finish(LightmapRegion3D& region, RowRunner run);

    // The mesh is the one whose lightmap coordinates place the region.
    static void finish(const MeshData3D& mesh, LightmapRegion3D& region, RowRunner run);

  private:
    static void smooth(LightmapRegion3D& region, RowRunner run);

    // Gives each texel whose light does not count the mean of its neighbors that count, first inside its chart and then past the edges of the charts, and the mean of the whole region where neither reaches.
    static void fill(LightmapRegion3D& region);
    static void stitch(const MeshData3D& mesh, LightmapRegion3D& region);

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

    static void pass(const LightmapRegion3D& region, LightmapRegion3D& result, int step, RowRunner run);
    static void filterTexel(const LightmapRegion3D& region, LightmapRegion3D& result, int step, int column, int row);

    // The variance around a texel, since that of one texel is noise itself.
    [[nodiscard]] static float getVariance(const LightmapRegion3D& region, int column, int row) noexcept;
    [[nodiscard]] static float getLuminance(math::Vec3 light) noexcept;
    static void grow(LightmapRegion3D& region, bool insideCharts);
    [[nodiscard]] static bool growTexel(const LightmapRegion3D& region, std::span<const std::uint8_t> counts, bool insideCharts, std::size_t texel, Texel& grown) noexcept;
};

} // namespace haylen::graphics3d
