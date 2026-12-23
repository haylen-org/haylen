#pragma once

#include <cstdint>
#include <vector>

#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::tools::model {

// The light that a bake gathered for the texels of one copy of a mesh, the top row first: the illuminance of each texel with the variance of its luminance, the normal of its surface, its chart, or `LightmapTexels::kNoChart` for a texel that no filter reads, and whether its light counts, which it does not for a texel inside a wall.
struct LightmapRegion {
    int width = 0;
    int height = 0;
    std::vector<math::Vec3> light{};
    std::vector<float> variance{};
    std::vector<math::Vec3> normals{};
    std::vector<std::uint32_t> charts{};
    std::vector<std::uint8_t> counts{};

    // The directions that the light comes from in the frame of the lightmap at each texel, as `LightTracer::Gathered` holds them, and the shares of the direct light of the mixed lights of each channel that reach the texel, each empty for a bake without them.
    std::vector<math::Vec4> directions{};
    std::vector<math::Vec4> masks{};
};

} // namespace haylen::tools::model
