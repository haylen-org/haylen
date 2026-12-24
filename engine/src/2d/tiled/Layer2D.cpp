#include "haylen/2d/tiled/Layer2D.hpp"

#include <algorithm>
#include <stdexcept>

namespace haylen::tiled {

bool Layer2D::isChunkInReach(std::int64_t x, std::int64_t y, std::int64_t width, std::int64_t height) noexcept {
    const bool columns = x >= -kMaxChunkReach && x <= kMaxChunkReach && width >= 0 && width <= kMaxChunkReach - x;
    const bool rows = y >= -kMaxChunkReach && y <= kMaxChunkReach && height >= 0 && height <= kMaxChunkReach - y;
    return columns && rows;
}

std::string_view Layer2D::kindName(Kind value) noexcept {
    switch (value) {
    case Kind::Tile:
        return "tile";
    case Kind::Object:
        return "object";
    case Kind::Image:
        return "image";
    case Kind::Group:
        return "group";
    }

    return "tile";
}

std::uint32_t Layer2D::getGid(int column, int row) const noexcept {
    if (!infinite) {
        if (column < 0 || row < 0 || column >= width || row >= height) {
            return 0;
        }

        return gids[static_cast<std::size_t>(row * width + column)];
    }

    for (const Chunk& chunk : chunks) {
        if (column >= chunk.x && row >= chunk.y && column < chunk.x + chunk.width && row < chunk.y + chunk.height) {
            return chunk.gids[static_cast<std::size_t>((row - chunk.y) * chunk.width + (column - chunk.x))];
        }
    }

    return 0;
}

bool Layer2D::contains(int column, int row) const noexcept {
    if (!infinite) {
        return column >= 0 && row >= 0 && column < width && row < height;
    }

    return std::ranges::any_of(chunks, [column, row](const Chunk& chunk) { return column >= chunk.x && row >= chunk.y && column < chunk.x + chunk.width && row < chunk.y + chunk.height; });
}

void Layer2D::requireCell(int column, int row) const {
    if (!contains(column, row)) {
        throw std::out_of_range(infinite ? "The cell is outside every chunk of the infinite tile layer." : "The cell is outside the tile layer.");
    }
}

void Layer2D::setGid(int column, int row, std::uint32_t value) {
    requireCell(column, row);
    if (!infinite) {
        gids[static_cast<std::size_t>(row * width + column)] = value;
        return;
    }

    for (Chunk& chunk : chunks) {
        if (column >= chunk.x && row >= chunk.y && column < chunk.x + chunk.width && row < chunk.y + chunk.height) {
            chunk.gids[static_cast<std::size_t>((row - chunk.y) * chunk.width + (column - chunk.x))] = value;
            return;
        }
    }
}

} // namespace haylen::tiled
