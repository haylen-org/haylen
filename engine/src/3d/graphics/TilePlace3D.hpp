#pragma once

#include <array>

#include "haylen/3d/graphics/ViewTile3D.hpp"

namespace haylen::graphics3d {

// The numbers that place the pixels of an image of an effect of a 3D view in the whole image that the view draws a part of, so the noise of the effect follows the place of each pixel in the whole image and its lookups stay within the reach of the tile.
class TilePlace3D final {
  public:
    // The offset of the pixels of an image `divisor` times smaller than the view, of `height` pixels of the view, in the rows as they lie in memory, from their place in the whole image, and the most pixels of that image that a lookup lands away from its pixel, 0 for no bound.
    [[nodiscard]] static std::array<float, 3> locate(const ViewTile3D& tile, int height, bool rowsFromBottom, int divisor) noexcept;
};

} // namespace haylen::graphics3d
