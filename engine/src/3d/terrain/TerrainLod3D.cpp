#include "haylen/3d/terrain/TerrainLod3D.hpp"

#include <array>
#include <cmath>
#include <stdexcept>

namespace haylen::terrain3d {

void TerrainLod3D::checkTiles(std::span<const Tile> tiles) const {
    for (std::size_t index = 0; index < tiles.size(); ++index) {
        if (tiles[index].terrain == nullptr) {
            throw std::invalid_argument("Every tile of the level of detail of a terrain needs its terrain.");
        }

        const Terrain3D::Options& first = tiles.front().terrain->getOptions();
        const Terrain3D::Options& options = tiles[index].terrain->getOptions();
        if (options.resolution != first.resolution || options.size != first.size || options.chunkCells != first.chunkCells) {
            throw std::invalid_argument("The tiles of a terrain share one resolution, size and \"chunkCells\", so their chunks meet.");
        }

        for (std::size_t other = 0; other < index; ++other) {
            if (tiles[other].column == tiles[index].column && tiles[other].row == tiles[index].row) {
                throw std::invalid_argument("Two tiles of a terrain lie at the same place of its grid.");
            }
        }
    }
}

std::optional<std::size_t> TerrainLod3D::findTile(std::span<const Tile> tiles, int column, int row) noexcept {
    for (std::size_t index = 0; index < tiles.size(); ++index) {
        if (tiles[index].column == column && tiles[index].row == row) {
            return index;
        }
    }

    return std::nullopt;
}

math::Box3D TerrainLod3D::getBounds(const Terrain3D& terrain, int level, int column, int row) {
    const Terrain3D::Range& range = terrain.getRange(level, column, row);
    const Terrain3D::Options& options = terrain.getOptions();
    const float side = static_cast<float>(options.chunkCells << level) * terrain.getSpacing();
    const math::Vec3 corner = options.position + math::Vec3{static_cast<float>(column) * side, 0.0F, static_cast<float>(row) * side};
    return {corner + math::Vec3{0.0F, range.minimum, 0.0F}, corner + math::Vec3{side, range.maximum, side}};
}

// Splits the quadtree of every tile from its root while the viewer is near enough.
void TerrainLod3D::split(std::span<const Tile> tiles, math::Vec3 viewer, const Options& options) {
    leaves.clear();
    for (std::size_t tile = 0; tile < tiles.size(); ++tile) {
        const Terrain3D& terrain = *tiles[tile].terrain;
        pending.clear();
        pending.push_back(Leaf{.tile = tile, .level = terrain.getLevelCount() - 1, .column = 0, .row = 0});
        while (!pending.empty()) {
            const Leaf node = pending.back();
            pending.pop_back();
            const math::Box3D bounds = getBounds(terrain, node.level, node.column, node.row);
            const float side = bounds.max.x - bounds.min.x;
            const float distance = math::Vec3::distance(viewer, bounds.clamp(viewer));
            if (node.level == 0 || distance >= options.lodDistance * side) {
                leaves.push_back(node);
                continue;
            }

            for (int child = 0; child < 4; ++child) {
                pending.push_back(Leaf{.tile = tile, .level = node.level - 1, .column = node.column * 2 + child % 2, .row = node.row * 2 + child / 2});
            }
        }
    }
}

// Marks each of the smallest chunks of every tile with the level of the leaf that covers it.
void TerrainLod3D::fillLevels(std::span<const Tile> tiles) {
    const int side = tiles.front().terrain->getChunksPerSide(0);
    const auto area = static_cast<std::size_t>(side) * static_cast<std::size_t>(side);
    levels.assign(area * tiles.size(), -1);
    for (const Leaf& leaf : leaves) {
        const int span = 1 << leaf.level;
        for (int row = leaf.row * span; row < (leaf.row + 1) * span; ++row) {
            for (int column = leaf.column * span; column < (leaf.column + 1) * span; ++column) {
                levels[leaf.tile * area + static_cast<std::size_t>(row) * static_cast<std::size_t>(side) + static_cast<std::size_t>(column)] = static_cast<std::int8_t>(leaf.level);
            }
        }
    }
}

// The level of the leaf over a smallest chunk, whose place may lie in a tile next to the one it counts from, or -1 where no tile lies.
int TerrainLod3D::getLevelAt(std::span<const Tile> tiles, std::size_t tile, int column, int row) const noexcept {
    const int side = tiles.front().terrain->getChunksPerSide(0);
    const int tileColumn = column < 0 ? -1 : (column >= side ? 1 : 0);
    const int tileRow = row < 0 ? -1 : (row >= side ? 1 : 0);
    std::size_t owner = tile;
    if (tileColumn != 0 || tileRow != 0) {
        const std::optional<std::size_t> neighbor = findTile(tiles, tiles[tile].column + tileColumn, tiles[tile].row + tileRow);
        if (!neighbor) {
            return -1;
        }
        owner = *neighbor;
    }

    const int localColumn = column - tileColumn * side;
    const int localRow = row - tileRow * side;
    const auto area = static_cast<std::size_t>(side) * static_cast<std::size_t>(side);
    return levels[owner * area + static_cast<std::size_t>(localRow) * static_cast<std::size_t>(side) + static_cast<std::size_t>(localColumn)];
}

// Splits every leaf that touches a leaf more than one level finer, and answers whether any split.
bool TerrainLod3D::balance(std::span<const Tile> tiles) {
    bool splitAny = false;
    balanced.clear();
    for (const Leaf& leaf : leaves) {
        const int span = 1 << leaf.level;
        const int column = leaf.column * span;
        const int row = leaf.row * span;
        bool tooCoarse = false;
        for (int step = 0; step < span && leaf.level > 1 && !tooCoarse; ++step) {
            const std::array<int, 4> around = {getLevelAt(tiles, leaf.tile, column - 1, row + step), getLevelAt(tiles, leaf.tile, column + span, row + step), getLevelAt(tiles, leaf.tile, column + step, row - 1), getLevelAt(tiles, leaf.tile, column + step, row + span)};
            for (const int level : around) {
                tooCoarse = tooCoarse || (level >= 0 && level < leaf.level - 1);
            }
        }
        if (!tooCoarse) {
            balanced.push_back(leaf);
            continue;
        }

        splitAny = true;
        for (int child = 0; child < 4; ++child) {
            balanced.push_back(Leaf{.tile = leaf.tile, .level = leaf.level - 1, .column = leaf.column * 2 + child % 2, .row = leaf.row * 2 + child / 2});
        }
    }

    // Copying keeps the storage of each list, so the next selection of the same chunks allocates nothing.
    leaves.assign(balanced.begin(), balanced.end());
    return splitAny;
}

std::uint8_t TerrainLod3D::getStitches(std::span<const Tile> tiles, const Leaf& leaf) const noexcept {
    const int span = 1 << leaf.level;
    const int column = leaf.column * span;
    const int row = leaf.row * span;
    bool minX = false;
    bool maxX = false;
    bool minZ = false;
    bool maxZ = false;
    for (int step = 0; step < span; ++step) {
        minX = minX || getLevelAt(tiles, leaf.tile, column - 1, row + step) > leaf.level;
        maxX = maxX || getLevelAt(tiles, leaf.tile, column + span, row + step) > leaf.level;
        minZ = minZ || getLevelAt(tiles, leaf.tile, column + step, row - 1) > leaf.level;
        maxZ = maxZ || getLevelAt(tiles, leaf.tile, column + step, row + span) > leaf.level;
    }

    const std::uint8_t none = 0;
    const std::uint8_t edgesX = (minX ? kMinX : none) | (maxX ? kMaxX : none);
    const std::uint8_t edgesZ = (minZ ? kMinZ : none) | (maxZ ? kMaxZ : none);
    return edgesX | edgesZ;
}

std::span<const TerrainLod3D::Chunk> TerrainLod3D::select(std::span<const Tile> tiles, math::Vec3 viewer, const Options& options) {
    if (!(options.lodDistance > 0.0F) || !std::isfinite(options.lodDistance)) {
        throw std::invalid_argument("The \"lodDistance\" of a terrain is a finite number above zero, the share of its side within which a chunk splits.");
    }
    if (!viewer.isFinite()) {
        throw std::invalid_argument("The viewer of the level of detail of a terrain must be a finite point.");
    }

    chunks.clear();
    if (tiles.empty()) {
        return chunks;
    }

    checkTiles(tiles);
    split(tiles, viewer, options);
    fillLevels(tiles);
    while (balance(tiles)) {
        fillLevels(tiles);
    }

    for (const Leaf& leaf : leaves) {
        const Terrain3D& terrain = *tiles[leaf.tile].terrain;
        const std::uint32_t revision = terrain.getRange(leaf.level, leaf.column, leaf.row).revision;
        chunks.push_back(Chunk{.tile = leaf.tile, .level = leaf.level, .column = leaf.column, .row = leaf.row, .stitches = getStitches(tiles, leaf), .bounds = getBounds(terrain, leaf.level, leaf.column, leaf.row), .revision = revision});
    }

    return chunks;
}

math::Vec3 TerrainLod3D::getOrigin(const Terrain3D& terrain, const Chunk& chunk) noexcept {
    const float side = static_cast<float>(terrain.getOptions().chunkCells << chunk.level) * terrain.getSpacing();
    return terrain.getOptions().position + math::Vec3{static_cast<float>(chunk.column) * side, 0.0F, static_cast<float>(chunk.row) * side};
}

// The height in the world of a sample, whose place may lie past the edge of its tile in the tile next to it, which shares the samples of the edge.
std::optional<float> TerrainLod3D::getWorldHeight(std::span<const Tile> tiles, std::size_t tile, int column, int row) noexcept {
    const Terrain3D& terrain = *tiles[tile].terrain;
    const int last = terrain.getOptions().resolution - 1;
    const int tileColumn = column < 0 ? -1 : (column > last ? 1 : 0);
    const int tileRow = row < 0 ? -1 : (row > last ? 1 : 0);
    const Terrain3D* owner = &terrain;
    if (tileColumn != 0 || tileRow != 0) {
        const std::optional<std::size_t> neighbor = findTile(tiles, tiles[tile].column + tileColumn, tiles[tile].row + tileRow);
        if (!neighbor) {
            return std::nullopt;
        }
        owner = tiles[*neighbor].terrain;
    }

    const int localColumn = column - tileColumn * last;
    const int localRow = row - tileRow * last;
    return owner->getOptions().position.y + owner->getHeights()[static_cast<std::size_t>(localRow) * static_cast<std::size_t>(last + 1) + static_cast<std::size_t>(localColumn)];
}

// The rise of the surface for each meter along x and z at a sample, measured across its neighbors and only on one side at the edge of the world.
math::Vec3 TerrainLod3D::getSlope(std::span<const Tile> tiles, std::size_t tile, int column, int row) noexcept {
    const float spacing = tiles[tile].terrain->getSpacing();
    const float middle = getWorldHeight(tiles, tile, column, row).value_or(0.0F);
    const std::optional<float> left = getWorldHeight(tiles, tile, column - 1, row);
    const std::optional<float> right = getWorldHeight(tiles, tile, column + 1, row);
    const std::optional<float> front = getWorldHeight(tiles, tile, column, row - 1);
    const std::optional<float> back = getWorldHeight(tiles, tile, column, row + 1);
    const float alongX = (right.value_or(middle) - left.value_or(middle)) / (spacing * static_cast<float>((left ? 1 : 0) + (right ? 1 : 0)));
    const float alongZ = (back.value_or(middle) - front.value_or(middle)) / (spacing * static_cast<float>((front ? 1 : 0) + (back ? 1 : 0)));
    return {alongX, 0.0F, alongZ};
}

graphics3d::MeshData3D TerrainLod3D::buildMesh(std::span<const Tile> tiles, const Chunk& chunk) {
    if (chunk.tile >= tiles.size() || tiles[chunk.tile].terrain == nullptr) {
        throw std::invalid_argument("The chunk names a tile that the list of tiles does not hold.");
    }

    const Terrain3D& terrain = *tiles[chunk.tile].terrain;
    const Terrain3D::Options& options = terrain.getOptions();
    const Terrain3D::Range& range = terrain.getRange(chunk.level, chunk.column, chunk.row);
    const int cells = options.chunkCells;
    const int vertices = cells + 1;
    const int step = 1 << chunk.level;
    const int firstColumn = chunk.column * cells * step;
    const int firstRow = chunk.row * cells * step;
    const float spacing = terrain.getSpacing();
    const math::Vec3 origin = getOrigin(terrain, chunk);
    const auto side = static_cast<std::size_t>(options.resolution);

    graphics3d::MeshData3D data;
    const auto count = static_cast<std::size_t>(vertices) * static_cast<std::size_t>(vertices);
    data.positions.reserve(count);
    data.normals.reserve(count);
    data.tangents.reserve(count);
    data.uv0.reserve(count);
    data.uv1.reserve(count);
    for (int j = 0; j < vertices; ++j) {
        for (int i = 0; i < vertices; ++i) {
            const int column = firstColumn + i * step;
            const int row = firstRow + j * step;
            float height = terrain.getSample(column, row);

            // An odd vertex on an edge that meets a coarser chunk lies on the line between the samples that the coarser chunk keeps.
            const bool oddAlongX = i % 2 == 1;
            const bool oddAlongZ = j % 2 == 1;
            if (oddAlongX && (((chunk.stitches & kMinZ) != 0 && j == 0) || ((chunk.stitches & kMaxZ) != 0 && j == cells))) {
                height = 0.5F * (terrain.getSample(column - step, row) + terrain.getSample(column + step, row));
            }
            if (oddAlongZ && (((chunk.stitches & kMinX) != 0 && i == 0) || ((chunk.stitches & kMaxX) != 0 && i == cells))) {
                height = 0.5F * (terrain.getSample(column, row - step) + terrain.getSample(column, row + step));
            }

            const math::Vec3 slope = getSlope(tiles, chunk.tile, column, row);
            const float x = static_cast<float>(i * step) * spacing;
            const float z = static_cast<float>(j * step) * spacing;
            data.positions.push_back({x, height, z});
            data.normals.push_back(math::Vec3{-slope.x, 1.0F, -slope.z}.getNormalized());
            const math::Vec3 tangent = math::Vec3{1.0F, slope.x, 0.0F}.getNormalized();
            data.tangents.push_back({tangent.x, tangent.y, tangent.z, -1.0F});
            data.uv0.push_back({origin.x + x, origin.z + z});
            data.uv1.push_back({(static_cast<float>(column) + 0.5F) / static_cast<float>(side), (static_cast<float>(row) + 0.5F) / static_cast<float>(side)});
        }
    }

    data.indices.reserve(static_cast<std::size_t>(cells) * static_cast<std::size_t>(cells) * 6);
    for (int j = 0; j < cells; ++j) {
        for (int i = 0; i < cells; ++i) {
            const int column = firstColumn + i * step;
            const int row = firstRow + j * step;
            const auto corner = static_cast<std::uint32_t>(j * vertices + i);
            const auto above = corner + static_cast<std::uint32_t>(vertices);
            if (range.holes == 0) {
                data.indices.insert(data.indices.end(), {corner, above, above + 1, corner, above + 1, corner + 1});
                continue;
            }

            // A cell of the smallest chunks keeps each triangle without a hole at its corners, and a larger cell drops both triangles when a sample under it is a hole.
            if (step > 1) {
                if (!terrain.hasHole(column, row, column + step, row + step)) {
                    data.indices.insert(data.indices.end(), {corner, above, above + 1, corner, above + 1, corner + 1});
                }
                continue;
            }

            if (terrain.isHole(column, row) || terrain.isHole(column + 1, row + 1)) {
                continue;
            }
            if (!terrain.isHole(column, row + 1)) {
                data.indices.insert(data.indices.end(), {corner, above, above + 1});
            }
            if (!terrain.isHole(column + 1, row)) {
                data.indices.insert(data.indices.end(), {corner, above + 1, corner + 1});
            }
        }
    }

    data.recomputeBounds();
    return data;
}

} // namespace haylen::terrain3d
