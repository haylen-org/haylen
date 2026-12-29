#include "haylen/2d/procedural/Autotile2D.hpp"

#include <algorithm>
#include <stdexcept>

#include "haylen/2d/tiled/WangSet2D.hpp"

namespace haylen::procedural2d {

constexpr std::array<std::int8_t, 256> Autotile2D::kBlobIndices = makeBlobIndices();
const Autotile2D::Options Autotile2D::kDefaultOptions{};
const Autotile2D::WangOptions Autotile2D::kDefaultWangOptions{};

bool Autotile2D::matches(const spatial2d::CellGrid2D& terrain, spatial2d::Cell2D cell, std::int32_t value, bool edgesMatch) noexcept {
    return terrain.contains(cell) ? terrain[cell] == value : edgesMatch;
}

std::uint8_t Autotile2D::getMask4(const spatial2d::CellGrid2D& terrain, spatial2d::Cell2D cell, const Options& options) noexcept {
    const std::int32_t value = terrain[cell];
    unsigned mask = 0;
    for (std::size_t side = 0; side < 4; ++side) {
        const spatial2d::Cell2D offset = kOffsets[side * 2];

        if (matches(terrain, {cell.x + offset.x, cell.y + offset.y}, value, options.edgesMatch)) {
            mask |= 1U << side;
        }
    }

    return static_cast<std::uint8_t>(mask);
}

std::uint8_t Autotile2D::getMask8(const spatial2d::CellGrid2D& terrain, spatial2d::Cell2D cell, const Options& options) noexcept {
    const std::int32_t value = terrain[cell];
    unsigned mask = 0;
    for (std::size_t bit = 0; bit < kOffsets.size(); ++bit) {
        if (matches(terrain, {cell.x + kOffsets[bit].x, cell.y + kOffsets[bit].y}, value, options.edgesMatch)) {
            mask |= 1U << bit;
        }
    }

    return reduce(mask);
}

int Autotile2D::getBlobIndex(std::uint8_t mask) noexcept {
    return kBlobIndices[mask];
}

spatial2d::CellGrid2D Autotile2D::apply4(const spatial2d::CellGrid2D& terrain, std::int32_t value, const Options& options) {
    spatial2d::CellGrid2D result(terrain.getWidth(), terrain.getHeight(), -1);
    for (int y = 0; y < terrain.getHeight(); ++y) {
        for (int x = 0; x < terrain.getWidth(); ++x) {
            if (terrain[{x, y}] == value) {
                result.set({x, y}, getMask4(terrain, {x, y}, options));
            }
        }
    }

    return result;
}

spatial2d::CellGrid2D Autotile2D::apply8(const spatial2d::CellGrid2D& terrain, std::int32_t value, const Options& options) {
    spatial2d::CellGrid2D result(terrain.getWidth(), terrain.getHeight(), -1);
    for (int y = 0; y < terrain.getHeight(); ++y) {
        for (int x = 0; x < terrain.getWidth(); ++x) {
            if (terrain[{x, y}] == value) {
                result.set({x, y}, getBlobIndex(getMask8(terrain, {x, y}, options)));
            }
        }
    }

    return result;
}

std::uint8_t Autotile2D::colorAt(const spatial2d::CellGrid2D& colors, spatial2d::Cell2D cell) noexcept {
    return colors.contains(cell) ? static_cast<std::uint8_t>(std::clamp(colors[cell], 0, 254)) : std::uint8_t{0};
}

// Chooses among the tiles whose Wang id matches every wanted position, with the same choice for the same cell and seed.
std::int32_t Autotile2D::pickWangTile(const tiled::WangSet2D& set, const std::array<std::uint8_t, 8>& wanted, int x, int y, std::uint64_t seed) noexcept {
    std::uint32_t matchCount = 0;
    std::int32_t chosen = -1;
    std::uint64_t hash = seed ^ (static_cast<std::uint64_t>(static_cast<std::uint32_t>(x)) * 0x9E3779B97F4A7C15ULL) ^ (static_cast<std::uint64_t>(static_cast<std::uint32_t>(y)) * 0xC2B2AE3D27D4EB4FULL);
    for (const tiled::WangSet2D::Tile& tile : set.tiles) {
        bool matching = true;
        for (std::size_t position = 0; position < wanted.size() && matching; ++position) {
            matching = wanted[position] == kAny || wanted[position] == tile.wangId[position];
        }

        if (!matching) {
            continue;
        }

        // Reservoir sampling keeps one match with equal chances without storing them all.
        ++matchCount;
        hash = (hash ^ (hash >> 31U)) * 0xBF58476D1CE4E5B9ULL;
        if (hash % matchCount == 0) {
            chosen = static_cast<std::int32_t>(tile.tileId);
        }
    }

    return chosen;
}

spatial2d::CellGrid2D Autotile2D::applyWang(const spatial2d::CellGrid2D& colors, const tiled::WangSet2D& set, const WangOptions& options) {
    const bool corners = set.kind == "corner" || set.kind == "mixed";
    if (!corners && set.kind != "edge") {
        throw std::invalid_argument("Wang sets must be of the \"corner\", \"edge\" or \"mixed\" kind.");
    }

    const int width = corners ? colors.getWidth() - 1 : colors.getWidth();
    const int height = corners ? colors.getHeight() - 1 : colors.getHeight();
    spatial2d::CellGrid2D result(width, height, -1);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            // Tiled orders Wang ids as top, top right, right, bottom right, bottom, bottom left, left and top left.
            std::array<std::uint8_t, 8> wanted{};
            if (corners) {
                wanted[1] = colorAt(colors, {x + 1, y});
                wanted[3] = colorAt(colors, {x + 1, y + 1});
                wanted[5] = colorAt(colors, {x, y + 1});
                wanted[7] = colorAt(colors, {x, y});
                if (set.kind == "mixed") {
                    wanted[0] = wanted[7] == wanted[1] ? wanted[1] : kAny;
                    wanted[2] = wanted[1] == wanted[3] ? wanted[3] : kAny;
                    wanted[4] = wanted[3] == wanted[5] ? wanted[5] : kAny;
                    wanted[6] = wanted[5] == wanted[7] ? wanted[7] : kAny;
                }
            } else {
                const std::uint8_t color = colorAt(colors, {x, y});
                if (color == 0) {
                    continue;
                }

                wanted[0] = colorAt(colors, {x, y - 1}) == color ? color : std::uint8_t{0};
                wanted[2] = colorAt(colors, {x + 1, y}) == color ? color : std::uint8_t{0};
                wanted[4] = colorAt(colors, {x, y + 1}) == color ? color : std::uint8_t{0};
                wanted[6] = colorAt(colors, {x - 1, y}) == color ? color : std::uint8_t{0};
            }

            result.set({x, y}, pickWangTile(set, wanted, x, y, options.seed));
        }
    }

    return result;
}

} // namespace haylen::procedural2d
