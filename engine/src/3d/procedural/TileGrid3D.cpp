#include "haylen/3d/procedural/TileGrid3D.hpp"

#include <array>
#include <format>
#include <stdexcept>

namespace haylen::procedural3d {

TileGrid3D::TileGrid3D(int columns, int rows, int layers) : width(columns), height(rows), depth(layers) {
    // Each side is checked against what the sides before it leave, so no product overflows.
    std::size_t cells = 1;
    for (const int side : {width, height, depth}) {
        if (side < 1 || static_cast<std::size_t>(side) > kMaxCells / cells) {
            throw std::invalid_argument(std::format("A grid of tiles needs at least one cell on each side and at most {} cells.", kMaxCells));
        }

        cells *= static_cast<std::size_t>(side);
    }

    tiles.resize(cells);
}

bool TileGrid3D::contains(const spatial3d::Cell3D& cell) const noexcept {
    return cell.x >= 0 && cell.y >= 0 && cell.z >= 0 && cell.x < width && cell.y < height && cell.z < depth;
}

TileGrid3D::Tile TileGrid3D::getTile(const spatial3d::Cell3D& cell) const noexcept {
    return contains(cell) ? tiles[getIndex(cell)] : Tile{};
}

void TileGrid3D::setTile(const spatial3d::Cell3D& cell, Tile tile) {
    if (!contains(cell)) {
        throw std::out_of_range(std::format("The cell ({}, {}, {}) is outside the grid of tiles.", cell.x, cell.y, cell.z));
    }
    if (tile.tile < kEmpty) {
        throw std::invalid_argument("A tile of a grid is a number from 0 on, or -1 for an empty cell.");
    }

    const int turns = tile.tile == kEmpty ? 0 : ((tile.turns % kTurns) + kTurns) % kTurns;
    tiles[getIndex(cell)] = {tile.tile, turns};
}

std::vector<math::Mat4> TileGrid3D::getTransforms(std::int32_t tile, const Layout& layout) const {
    if (!layout.origin.isFinite() || !layout.cellSize.isFinite() || !(layout.cellSize.x > 0.0F && layout.cellSize.y > 0.0F && layout.cellSize.z > 0.0F)) {
        throw std::invalid_argument("The cells of a grid of tiles need finite sides above zero and a finite origin.");
    }

    // The quarter turns are exact, so models that touch share their edges to the bit.
    static constexpr std::array<float, kTurns> kCosines{1.0F, 0.0F, -1.0F, 0.0F};
    static constexpr std::array<float, kTurns> kSines{0.0F, 1.0F, 0.0F, -1.0F};
    std::vector<math::Mat4> transforms;
    for (int z = 0; z < depth; ++z) {
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const Tile& item = tiles[getIndex({x, y, z})];
                if (item.tile != tile || tile == kEmpty) {
                    continue;
                }

                const math::Vec3 place{(static_cast<float>(x) + 0.5F) * layout.cellSize.x, static_cast<float>(y) * layout.cellSize.y, (static_cast<float>(z) + 0.5F) * layout.cellSize.z};
                const float cosine = kCosines[static_cast<std::size_t>(item.turns)];
                const float sine = kSines[static_cast<std::size_t>(item.turns)];
                const math::Vec3 position = layout.origin + place;
                transforms.push_back(math::Mat4::fromColumns({cosine, 0.0F, -sine, 0.0F}, {0.0F, 1.0F, 0.0F, 0.0F}, {sine, 0.0F, cosine, 0.0F}, {position.x, position.y, position.z, 1.0F}));
            }
        }
    }

    return transforms;
}

} // namespace haylen::procedural3d
