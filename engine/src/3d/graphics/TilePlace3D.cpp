#include "3d/graphics/TilePlace3D.hpp"

namespace haylen::graphics3d {

// Rows that run from the bottom count the place of the view from the bottom of the whole image.
std::array<float, 3> TilePlace3D::locate(const ViewTile3D& tile, int height, bool rowsFromBottom, int divisor) noexcept {
    const int row = rowsFromBottom ? tile.height - tile.y - height : tile.y;
    const auto scale = static_cast<float>(divisor);
    return {static_cast<float>(tile.x) / scale, static_cast<float>(row) / scale, static_cast<float>(tile.reach) / scale};
}

} // namespace haylen::graphics3d
