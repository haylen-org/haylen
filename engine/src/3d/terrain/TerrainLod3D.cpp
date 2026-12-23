#include "haylen/3d/terrain/TerrainLod3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

#include "haylen/core/Fnv1a.hpp"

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

// Splits the quadtree of every tile from its root while a viewer is near enough.
void TerrainLod3D::split(std::span<const Tile> tiles, std::span<const math::Vec3> viewers, const Options& options) {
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
            float distance = std::numeric_limits<float>::max();
            for (const math::Vec3& viewer : viewers) {
                distance = std::min(distance, math::Vec3::distance(viewer, bounds.clamp(viewer)));
            }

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

// No tile lies past the edge of the world, whose level is -1 and neither coarser nor finer.
TerrainLod3D::Edges TerrainLod3D::getEdges(std::span<const Tile> tiles, const Leaf& leaf) const noexcept {
    const int span = 1 << leaf.level;
    const int column = leaf.column * span;
    const int row = leaf.row * span;
    Edges edges;
    for (int step = 0; step < span; ++step) {
        const std::array<std::pair<std::uint8_t, int>, 4> around{{
            {kMinX, getLevelAt(tiles, leaf.tile, column - 1, row + step)},
            {kMaxX, getLevelAt(tiles, leaf.tile, column + span, row + step)},
            {kMinZ, getLevelAt(tiles, leaf.tile, column + step, row - 1)},
            {kMaxZ, getLevelAt(tiles, leaf.tile, column + step, row + span)},
        }};
        for (const auto& [edge, level] : around) {
            if (level > leaf.level) {
                edges.coarser = static_cast<std::uint8_t>(edges.coarser | edge);
            } else if (level >= 0 && level < leaf.level) {
                edges.finer = static_cast<std::uint8_t>(edges.finer | edge);
            }
        }
    }

    return edges;
}

// A chunk along the edge of its tile also reads the samples of the tile beside it one step past the edge, which lie in the chunk of the same level there.
std::uint32_t TerrainLod3D::getRevision(std::span<const Tile> tiles, const Leaf& leaf) {
    const Tile& tile = tiles[leaf.tile];
    const std::uint32_t own = tile.terrain->getRange(leaf.level, leaf.column, leaf.row).revision;
    const int last = tile.terrain->getChunksPerSide(leaf.level) - 1;
    const std::array<Leaf, 4> beside{{
        {.level = leaf.level, .column = leaf.column - 1, .row = leaf.row},
        {.level = leaf.level, .column = leaf.column + 1, .row = leaf.row},
        {.level = leaf.level, .column = leaf.column, .row = leaf.row - 1},
        {.level = leaf.level, .column = leaf.column, .row = leaf.row + 1},
    }};
    core::Fnv1a<std::uint32_t> mixed(own);
    bool joined = false;
    for (std::size_t edge = 0; edge < beside.size(); ++edge) {
        const int tileColumn = beside[edge].column < 0 ? -1 : (beside[edge].column > last ? 1 : 0);
        const int tileRow = beside[edge].row < 0 ? -1 : (beside[edge].row > last ? 1 : 0);
        if (tileColumn == 0 && tileRow == 0) {
            continue;
        }

        if (const std::optional<std::size_t> neighbor = findTile(tiles, tile.column + tileColumn, tile.row + tileRow)) {
            const Terrain3D& terrain = *tiles[*neighbor].terrain;
            mixed.mix(static_cast<std::uint32_t>(edge + 1));
            mixed.mix(terrain.getRange(leaf.level, beside[edge].column - tileColumn * (last + 1), beside[edge].row - tileRow * (last + 1)).revision);
            joined = true;
        }
    }

    return joined ? mixed.getValue() : own;
}

std::span<const TerrainLod3D::Chunk> TerrainLod3D::select(std::span<const Tile> tiles, math::Vec3 viewer, const Options& options) {
    return select(tiles, std::span(&viewer, 1), options);
}

std::span<const TerrainLod3D::Chunk> TerrainLod3D::select(std::span<const Tile> tiles, std::span<const math::Vec3> viewers, const Options& options) {
    if (!(options.lodDistance > 0.0F) || !std::isfinite(options.lodDistance)) {
        throw std::invalid_argument("The \"lodDistance\" of a terrain is a finite number above zero, the share of its side within which a chunk splits.");
    }
    if (viewers.empty() || !std::ranges::all_of(viewers, &math::Vec3::isFinite)) {
        throw std::invalid_argument("The level of detail of a terrain needs a viewer, and each viewer must be a finite point.");
    }

    chunks.clear();
    if (tiles.empty()) {
        return chunks;
    }

    checkTiles(tiles);
    split(tiles, viewers, options);
    fillLevels(tiles);
    while (balance(tiles)) {
        fillLevels(tiles);
    }

    for (const Leaf& leaf : leaves) {
        const Terrain3D& terrain = *tiles[leaf.tile].terrain;
        const Edges edges = getEdges(tiles, leaf);
        chunks.push_back(Chunk{.tile = leaf.tile, .level = leaf.level, .column = leaf.column, .row = leaf.row, .stitches = edges.coarser, .finerEdges = edges.finer, .bounds = getBounds(terrain, leaf.level, leaf.column, leaf.row), .revision = getRevision(tiles, leaf)});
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
math::Vec2 TerrainLod3D::getSlope(std::span<const Tile> tiles, std::size_t tile, int column, int row) noexcept {
    const float spacing = tiles[tile].terrain->getSpacing();
    const float middle = getWorldHeight(tiles, tile, column, row).value_or(0.0F);
    const std::optional<float> left = getWorldHeight(tiles, tile, column - 1, row);
    const std::optional<float> right = getWorldHeight(tiles, tile, column + 1, row);
    const std::optional<float> front = getWorldHeight(tiles, tile, column, row - 1);
    const std::optional<float> back = getWorldHeight(tiles, tile, column, row + 1);
    const float alongX = (right.value_or(middle) - left.value_or(middle)) / (spacing * static_cast<float>((left ? 1 : 0) + (right ? 1 : 0)));
    const float alongZ = (back.value_or(middle) - front.value_or(middle)) / (spacing * static_cast<float>((front ? 1 : 0) + (back ? 1 : 0)));
    return {alongX, alongZ};
}

graphics3d::MeshData3D TerrainLod3D::buildMesh(std::span<const Tile> tiles, const Chunk& chunk) {
    return buildMesh(readSamples(tiles, chunk));
}

TerrainLod3D::Samples TerrainLod3D::readSamples(std::span<const Tile> tiles, const Chunk& chunk) {
    if (chunk.tile >= tiles.size() || tiles[chunk.tile].terrain == nullptr) {
        throw std::invalid_argument("The chunk names a tile that the list of tiles does not hold.");
    }

    const Tile& tile = tiles[chunk.tile];
    const Terrain3D& terrain = *tile.terrain;
    const Terrain3D::Options& options = terrain.getOptions();
    const Terrain3D::Range& range = terrain.getRange(chunk.level, chunk.column, chunk.row);
    const int cells = options.chunkCells;
    const int vertices = cells + 1;
    const int step = 1 << chunk.level;
    const int firstColumn = chunk.column * cells * step;
    const int firstRow = chunk.row * cells * step;
    const float spacing = terrain.getSpacing();
    const float texel = 1.0F / static_cast<float>(options.resolution);

    Samples samples;
    samples.cells = cells;
    samples.step = static_cast<float>(step) * spacing;
    samples.corner = {static_cast<float>(tile.column) * options.size + static_cast<float>(firstColumn) * spacing, static_cast<float>(tile.row) * options.size + static_cast<float>(firstRow) * spacing};
    samples.place = {(static_cast<float>(firstColumn) + 0.5F) * texel, (static_cast<float>(firstRow) + 0.5F) * texel};
    samples.placeStep = static_cast<float>(step) * texel;

    const auto count = static_cast<std::size_t>(vertices) * static_cast<std::size_t>(vertices);
    samples.heights.reserve(count);
    samples.slopes.reserve(count);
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

            samples.heights.push_back(height);
            samples.slopes.push_back(getSlope(tiles, chunk.tile, column, row));
        }
    }

    constexpr std::uint8_t kBoth = kFirstTriangle | kSecondTriangle;
    samples.triangles.assign(static_cast<std::size_t>(cells) * static_cast<std::size_t>(cells), kBoth);
    if (range.holes == 0) {
        return samples;
    }

    // A cell of the smallest chunks keeps each triangle without a hole at its corners, and a larger cell drops both triangles when a sample under it is a hole.
    for (int j = 0; j < cells; ++j) {
        for (int i = 0; i < cells; ++i) {
            const int column = firstColumn + i * step;
            const int row = firstRow + j * step;
            std::uint8_t& triangles = samples.triangles[static_cast<std::size_t>(j) * static_cast<std::size_t>(cells) + static_cast<std::size_t>(i)];
            if (step > 1) {
                triangles = terrain.hasHole(column, row, column + step, row + step) ? std::uint8_t{0} : kBoth;
                continue;
            }

            if (terrain.isHole(column, row) || terrain.isHole(column + 1, row + 1)) {
                triangles = 0;
                continue;
            }

            const std::uint8_t first = terrain.isHole(column, row + 1) ? std::uint8_t{0} : kFirstTriangle;
            const std::uint8_t second = terrain.isHole(column + 1, row) ? std::uint8_t{0} : kSecondTriangle;
            triangles = first | second;
        }
    }

    return samples;
}

graphics3d::MeshData3D TerrainLod3D::buildMesh(const Samples& samples) {
    const int cells = samples.cells;
    const int vertices = cells + 1;
    graphics3d::MeshData3D data;
    data.positions.reserve(samples.heights.size());
    data.normals.reserve(samples.heights.size());
    data.tangents.reserve(samples.heights.size());
    data.uv0.reserve(samples.heights.size());
    data.uv1.reserve(samples.heights.size());
    for (int j = 0; j < vertices; ++j) {
        for (int i = 0; i < vertices; ++i) {
            const auto vertex = static_cast<std::size_t>(j) * static_cast<std::size_t>(vertices) + static_cast<std::size_t>(i);
            const math::Vec2 slope = samples.slopes[vertex];
            const float x = static_cast<float>(i) * samples.step;
            const float z = static_cast<float>(j) * samples.step;
            data.positions.push_back({x, samples.heights[vertex], z});
            data.normals.push_back(math::Vec3{-slope.x, 1.0F, -slope.y}.getNormalized());
            const math::Vec3 tangent = math::Vec3{1.0F, slope.x, 0.0F}.getNormalized();
            data.tangents.push_back({tangent.x, tangent.y, tangent.z, -1.0F});
            data.uv0.push_back({samples.corner.x + x, samples.corner.y + z});
            data.uv1.push_back({samples.place.x + static_cast<float>(i) * samples.placeStep, samples.place.y + static_cast<float>(j) * samples.placeStep});
        }
    }

    data.indices.reserve(samples.triangles.size() * 6);
    for (int j = 0; j < cells; ++j) {
        for (int i = 0; i < cells; ++i) {
            const auto corner = static_cast<std::uint32_t>(j * vertices + i);
            const auto above = corner + static_cast<std::uint32_t>(vertices);
            const std::uint8_t triangles = samples.triangles[static_cast<std::size_t>(j) * static_cast<std::size_t>(cells) + static_cast<std::size_t>(i)];
            if ((triangles & kFirstTriangle) != 0) {
                data.indices.insert(data.indices.end(), {corner, above, above + 1});
            }
            if ((triangles & kSecondTriangle) != 0) {
                data.indices.insert(data.indices.end(), {corner, above + 1, corner + 1});
            }
        }
    }

    data.recomputeBounds();
    return data;
}

} // namespace haylen::terrain3d
