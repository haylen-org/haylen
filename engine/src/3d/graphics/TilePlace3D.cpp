#include "3d/graphics/TilePlace3D.hpp"

namespace haylen::graphics3d {

std::array<float, 3> TilePlace3D::locate(const ViewTile3D& tile, int divisor) noexcept {
    const auto scale = static_cast<float>(divisor);
    return {static_cast<float>(tile.x) / scale, static_cast<float>(tile.y) / scale, static_cast<float>(tile.reach) / scale};
}

} // namespace haylen::graphics3d
