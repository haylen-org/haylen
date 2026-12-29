#include "haylen/2d/tiled/Map2D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "2d/tiled/MapParser2D.hpp"
#include "haylen/2d/spatial/CellGrid2D.hpp"
#include "haylen/2d/tiled/MapQuery2D.hpp"
#include "haylen/2d/tiled/MapWriter2D.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::tiled {

const Map2D::GridOptions Map2D::kDefaultGridOptions{};

void Map2D::describe(core::TypeBuilder<Map2D>& type) {
    type.name("Map2D");
}

Map2D Map2D::parse(const core::Json& document, std::string_view file, const FileReader& read) {
    return MapParser2D::parse(document, file, read);
}

int Map2D::positiveModulo(int value, int divisor) noexcept {
    return ((value % divisor) + divisor) % divisor;
}

void Map2D::collectImages(const Layer2D& layer, std::vector<Image>& images) {
    if (layer.kind == Layer2D::Kind::Image && !layer.image.empty()) {
        images.push_back({layer.image, layer.transparentColor});
    }

    for (const Layer2D& child : layer.layers) {
        collectImages(child, images);
    }
}

void Map2D::attachLayer(Layer2D& layer, const TextureLoader& load) {
    if (layer.kind == Layer2D::Kind::Image && !layer.image.empty()) {
        layer.texture = load(layer.image);
    }

    for (Layer2D& child : layer.layers) {
        attachLayer(child, load);
    }
}

template <typename Layers> auto Map2D::findIn(Layers& candidates, std::string_view name, std::optional<Layer2D::Kind> kind) noexcept -> decltype(&candidates.front()) {
    for (auto& layer : candidates) {
        if (layer.name == name && (!kind || layer.kind == *kind)) {
            return &layer;
        }

        if (auto* found = findIn(layer.layers, name, kind)) {
            return found;
        }
    }

    return nullptr;
}

std::vector<Map2D::Image> Map2D::getImages() const {
    std::vector<Image> images;
    for (const TilesetReference& reference : tilesets) {
        const Tileset2D& tileset = *reference.tileset;
        if (!tileset.image.empty()) {
            images.push_back({.path = tileset.image, .transparentColor = tileset.transparentColor, .tilesTouch = tileset.tileCount > 1 && tileset.spacing == 0});
        }

        for (const auto& [id, tile] : tileset.tiles) {
            if (!tile.image.empty()) {
                images.push_back({.path = tile.image, .transparentColor = tileset.transparentColor});
            }
        }
    }

    for (const Layer2D& layer : layers) {
        collectImages(layer, images);
    }

    std::set<std::string, std::less<>> seen;
    std::erase_if(images, [&seen](const Image& image) { return !seen.insert(image.path).second; });
    return images;
}

void Map2D::attachTextures(const TextureLoader& load) {
    for (TilesetReference& reference : tilesets) {
        Tileset2D& tileset = *reference.tileset;
        if (!tileset.image.empty()) {
            tileset.texture = load(tileset.image);
        }

        for (auto& [id, tile] : tileset.tiles) {
            if (!tile.image.empty()) {
                tile.texture = load(tile.image);
            }
        }
    }

    for (Layer2D& layer : layers) {
        attachLayer(layer, load);
    }
}

const Map2D::TilesetReference* Map2D::findTileset(std::uint32_t gid) const noexcept {
    const std::uint32_t id = tileId(gid);
    if (id == 0) {
        return nullptr;
    }

    const TilesetReference* found = nullptr;
    for (const TilesetReference& reference : tilesets) {
        if (reference.firstGid <= id) {
            found = &reference;
        }
    }

    if (found == nullptr) {
        return nullptr;
    }

    // Image collections keep the ids of the tiles removed from them unused, so their ids can reach past the tile count.
    const Tileset2D& tileset = *found->tileset;
    const std::uint32_t local = id - found->firstGid;
    const bool holds = tileset.isCollection() ? tileset.findTile(local) != nullptr : local < static_cast<std::uint32_t>(tileset.tileCount);
    return holds ? found : nullptr;
}

const Layer2D* Map2D::findLayer(std::string_view name) const noexcept {
    return findIn(layers, name, std::nullopt);
}

const Layer2D* Map2D::findLayer(std::string_view name, Layer2D::Kind kind) const noexcept {
    return findIn(layers, name, kind);
}

const Layer2D* Map2D::findLayerById(std::uint32_t id) const noexcept {
    return findLayerIn(layers, id);
}

const Layer2D* Map2D::findLayerIn(const std::vector<Layer2D>& candidates, std::uint32_t id) noexcept {
    for (const Layer2D& layer : candidates) {
        if (layer.id == id) {
            return &layer;
        }

        if (const Layer2D* found = findLayerIn(layer.layers, id)) {
            return found;
        }
    }

    return nullptr;
}

Layer2D* Map2D::findLayer(std::string_view name) noexcept {
    return findIn(layers, name, std::nullopt);
}

Layer2D* Map2D::findLayer(std::string_view name, Layer2D::Kind kind) noexcept {
    return findIn(layers, name, kind);
}

math::Vec2 Map2D::cellToWorld(int column, int row) const noexcept {
    const float tileWidth = tileSize.x;
    const float tileHeight = tileSize.y;
    switch (orientation) {
    case Orientation::Orthogonal:
        return {static_cast<float>(column) * tileWidth, static_cast<float>(row) * tileHeight};
    case Orientation::Isometric:
        return {static_cast<float>(column - row) * tileWidth * 0.5F + static_cast<float>(height) * tileWidth * 0.5F, static_cast<float>(column + row) * tileHeight * 0.5F};
    case Orientation::Oblique:
        return objectToWorld({static_cast<float>(column) * tileWidth, static_cast<float>(row) * tileHeight});
    case Orientation::Staggered:
    case Orientation::Hexagonal:
        break;
    }

    const auto side = static_cast<float>(orientation == Orientation::Hexagonal ? hexSideLength : 0);
    const int staggeredParity = staggerIndex == spatial2d::Stagger2D::Index::Even ? 0 : 1;
    if (staggerAxis == spatial2d::Stagger2D::Axis::X) {
        const float columnWidth = (tileWidth + side) * 0.5F;
        const bool shifted = positiveModulo(column, 2) == staggeredParity;
        return {static_cast<float>(column) * columnWidth, static_cast<float>(row) * tileHeight + (shifted ? tileHeight * 0.5F : 0.0F)};
    }

    const float rowHeight = (tileHeight + side) * 0.5F;
    const bool shifted = positiveModulo(row, 2) == staggeredParity;
    return {static_cast<float>(column) * tileWidth + (shifted ? tileWidth * 0.5F : 0.0F), static_cast<float>(row) * rowHeight};
}

std::array<int, 2> Map2D::worldToCell(math::Vec2 position) const noexcept {
    const float tileWidth = tileSize.x;
    const float tileHeight = tileSize.y;
    if (orientation == Orientation::Orthogonal) {
        return {static_cast<int>(std::floor(position.x / tileWidth)), static_cast<int>(std::floor(position.y / tileHeight))};
    }

    if (orientation == Orientation::Isometric) {
        const float across = (position.x - static_cast<float>(height) * tileWidth * 0.5F) / (tileWidth * 0.5F);
        const float down = position.y / (tileHeight * 0.5F);
        return {static_cast<int>(std::floor((across + down) * 0.5F)), static_cast<int>(std::floor((down - across) * 0.5F))};
    }

    if (orientation == Orientation::Oblique) {
        // Undoes the shear, whose determinant parsing keeps away from zero.
        const float shearX = skew.x / tileHeight;
        const float shearY = skew.y / tileWidth;
        const float determinant = 1.0F - shearX * shearY;
        const math::Vec2 unskewed{(position.x - shearX * position.y) / determinant, (position.y - shearY * position.x) / determinant};
        return {static_cast<int>(std::floor(unskewed.x / tileWidth)), static_cast<int>(std::floor(unskewed.y / tileHeight))};
    }

    // Staggered and hexagonal cells are found by the nearest cell center, measured with the vertical axis scaled to match the horizontal one.
    const float aspect = tileWidth / tileHeight;
    const auto side = static_cast<float>(orientation == Orientation::Hexagonal ? hexSideLength : 0);
    const bool columnsShift = staggerAxis == spatial2d::Stagger2D::Axis::X;
    const float columnStep = columnsShift ? (tileWidth + side) * 0.5F : tileWidth;
    const float rowStep = columnsShift ? tileHeight : (tileHeight + side) * 0.5F;
    const int guessColumn = static_cast<int>(std::floor(position.x / columnStep));
    const int guessRow = static_cast<int>(std::floor(position.y / rowStep));
    std::array<int, 2> best{guessColumn, guessRow};
    float bestDistance = std::numeric_limits<float>::max();
    for (int column = guessColumn - 2; column <= guessColumn + 2; ++column) {
        for (int row = guessRow - 2; row <= guessRow + 2; ++row) {
            const math::Vec2 center = cellToWorld(column, row) + tileSize * 0.5F;
            const math::Vec2 delta{position.x - center.x, (position.y - center.y) * aspect};
            if (const float distance = delta.getLengthSquared(); distance < bestDistance) {
                bestDistance = distance;
                best = {column, row};
            }
        }
    }

    return best;
}

math::Vec2 Map2D::objectToWorld(math::Vec2 position) const noexcept {
    if (orientation == Orientation::Oblique) {
        // Each row slides right by the horizontal skew and each column slides down by the vertical skew.
        return {position.x + position.y / tileSize.y * skew.x, position.y + position.x / tileSize.x * skew.y};
    }

    if (orientation != Orientation::Isometric) {
        return position;
    }

    // Isometric object coordinates measure both axes in tile heights along the diamond edges.
    const float across = position.x / tileSize.y;
    const float down = position.y / tileSize.y;
    return {(across - down) * tileSize.x * 0.5F + static_cast<float>(height) * tileSize.x * 0.5F, (across + down) * tileSize.y * 0.5F};
}

math::Rect2D Map2D::getPixelBounds() const noexcept {
    const auto columns = static_cast<float>(width);
    const auto rows = static_cast<float>(height);
    switch (orientation) {
    case Orientation::Orthogonal:
        return {0.0F, 0.0F, columns * tileSize.x, rows * tileSize.y};
    case Orientation::Isometric:
        return {0.0F, 0.0F, (columns + rows) * tileSize.x * 0.5F, (columns + rows) * tileSize.y * 0.5F};
    case Orientation::Oblique: {
        const math::Vec2 across = objectToWorld({columns * tileSize.x, 0.0F});
        const math::Vec2 down = objectToWorld({0.0F, rows * tileSize.y});
        const math::Vec2 corner = across + down;
        const math::Vec2 low{std::min({0.0F, across.x, down.x, corner.x}), std::min({0.0F, across.y, down.y, corner.y})};
        const math::Vec2 high{std::max({0.0F, across.x, down.x, corner.x}), std::max({0.0F, across.y, down.y, corner.y})};
        return {low.x, low.y, high.x - low.x, high.y - low.y};
    }
    case Orientation::Staggered:
    case Orientation::Hexagonal:
        break;
    }

    const auto side = static_cast<float>(orientation == Orientation::Hexagonal ? hexSideLength : 0);
    if (staggerAxis == spatial2d::Stagger2D::Axis::X) {
        const float columnWidth = (tileSize.x + side) * 0.5F;
        return {0.0F, 0.0F, columns * columnWidth + (tileSize.x - columnWidth), rows * tileSize.y + tileSize.y * 0.5F};
    }

    const float rowHeight = (tileSize.y + side) * 0.5F;
    return {0.0F, 0.0F, columns * tileSize.x + tileSize.x * 0.5F, rows * rowHeight + (tileSize.y - rowHeight)};
}

void Map2D::applyPropertyTypes(const PropertyTypes2D& types) {
    properties = types.complete(properties, type);

    for (Layer2D& layer : layers) {
        applyToLayer(layer, types);
    }

    for (const TilesetReference& reference : tilesets) {
        Tileset2D& tileset = *reference.tileset;
        tileset.properties = types.complete(tileset.properties, tileset.type);
        for (auto& [id, tile] : tileset.tiles) {
            tile.properties = types.complete(tile.properties, tile.type);
        }

        for (WangSet2D& set : tileset.wangSets) {
            set.properties = types.complete(set.properties, set.type);
            for (WangSet2D::Color& color : set.colors) {
                color.properties = types.complete(color.properties, color.type);
            }
        }
    }
}

void Map2D::applyToLayer(Layer2D& layer, const PropertyTypes2D& types) {
    layer.properties = types.complete(layer.properties, layer.type);
    for (Object2D& object : layer.objects) {
        object.properties = types.complete(object.properties, object.type);
    }

    for (Layer2D& child : layer.layers) {
        applyToLayer(child, types);
    }
}

std::optional<std::span<const Map2D::Change>> Map2D::getChangesSince(std::uint64_t since) const noexcept {
    if (since == revision) {
        return std::span<const Change>{};
    }

    if (since > revision || changes.empty() || since + 1 < changes.front().revision) {
        return std::nullopt;
    }

    return std::span<const Change>(changes).subspan(static_cast<std::size_t>(since + 1 - changes.front().revision));
}

void Map2D::recordChange(Change::Kind kind, std::uint32_t layer, int column, int row, int columns, int rows) {
    // The older half goes at once, so a map that changes in every frame moves the list once in a while.
    if (changes.size() == kMaxChanges) {
        changes.erase(changes.begin(), changes.begin() + static_cast<std::ptrdiff_t>(kMaxChanges / 2));
    }

    ++revision;
    changes.push_back({.revision = revision, .kind = kind, .layer = layer, .column = column, .row = row, .width = columns, .height = rows});
}

void Map2D::recordRemoved(const Layer2D& layer) {
    recordChange(Change::Kind::Removed, layer.id);
    for (const Layer2D& child : layer.layers) {
        recordRemoved(child);
    }
}

Layer2D& Map2D::requireTileLayer(std::string_view name) {
    Layer2D* found = findLayer(name, Layer2D::Kind::Tile);
    if (found == nullptr) {
        throw std::invalid_argument("The map has no tile layer named \"" + std::string(name) + "\".");
    }

    return *found;
}

std::uint32_t Map2D::requireTile(std::int32_t value, std::uint32_t firstGid) const {
    const std::uint32_t gid = value < 0 ? 0U : firstGid + static_cast<std::uint32_t>(value);
    if (gid != 0 && findTileset(gid) == nullptr) {
        throw std::invalid_argument("The tile \"" + std::to_string(gid) + "\" belongs to no tileset of the map.");
    }

    return gid;
}

std::uint32_t Map2D::getTile(std::string_view layer, int column, int row) const {
    const Layer2D* found = findLayer(layer, Layer2D::Kind::Tile);
    if (found == nullptr) {
        throw std::invalid_argument("The map has no tile layer named \"" + std::string(layer) + "\".");
    }

    return found->getGid(column, row);
}

void Map2D::setTile(std::string_view layer, int column, int row, std::uint32_t gid) {
    Layer2D& found = requireTileLayer(layer);
    if (gid != 0 && findTileset(gid) == nullptr) {
        throw std::invalid_argument("The tile \"" + std::to_string(tileId(gid)) + "\" belongs to no tileset of the map.");
    }

    found.setGid(column, row, gid);
    recordChange(Change::Kind::Cells, found.id, column, row, 1, 1);
}

// The visibility of a layer is read where the map draws, so it records no change.
void Map2D::setLayerVisible(std::string_view layer, bool visible) {
    Layer2D* found = findLayer(layer);
    if (found == nullptr) {
        throw std::invalid_argument("The map has no layer named \"" + std::string(layer) + "\".");
    }

    found->visible = visible;
}

std::uint32_t Map2D::nextLayerId() const noexcept {
    std::uint32_t highest = 0;
    // clang-format off
    const auto visit = [&highest](const auto& self, const std::vector<Layer2D>& candidates) -> void {
        for (const Layer2D& layer : candidates) {
            highest = std::max(highest, layer.id);
            self(self, layer.layers);
        }
    };
    // clang-format on
    visit(visit, layers);
    return highest + 1;
}

std::uint32_t Map2D::addTileset(std::shared_ptr<Tileset2D> tileset) {
    if (!tileset || !(tileset->tileSize.x > 0.0F && tileset->tileSize.y > 0.0F) || tileset->tileCount <= 0) {
        throw std::invalid_argument("A tileset needs a positive tile size and at least one tile.");
    }

    const std::uint32_t firstGid = getNextFirstGid();
    tilesets.push_back({firstGid, std::move(tileset)});
    return firstGid;
}

// Image collections hold tiles past their tile count once tiles were removed from them.
std::uint32_t Map2D::getNextFirstGid() const noexcept {
    std::uint32_t next = 1;
    for (const TilesetReference& reference : tilesets) {
        const Tileset2D& tileset = *reference.tileset;
        const std::uint32_t described = tileset.tiles.empty() ? 0U : tileset.tiles.rbegin()->first + 1U;
        next = std::max(next, reference.firstGid + std::max(static_cast<std::uint32_t>(tileset.tileCount), described));
    }

    return next;
}

Layer2D& Map2D::addLayer(Layer2D layer) {
    if (layer.name.empty() || findLayer(layer.name) != nullptr) {
        throw std::invalid_argument("A layer of a map needs a name of its own, and \"" + layer.name + "\" is empty or taken.");
    }

    layer.id = nextLayerId();
    layer.infinite = layer.kind == Layer2D::Kind::Tile && infinite;
    if (layer.kind == Layer2D::Kind::Tile && !infinite) {
        layer.width = width;
        layer.height = height;
        layer.gids.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0U);
    }

    layers.push_back(std::move(layer));
    recordChange(Change::Kind::Layer, layers.back().id);
    return layers.back();
}

void Map2D::removeLayer(std::string_view name) {
    const auto found = std::ranges::find(layers, name, &Layer2D::name);
    if (found == layers.end()) {
        throw std::invalid_argument("The map has no layer named \"" + std::string(name) + "\" at its top level.");
    }

    recordRemoved(*found);
    layers.erase(found);
}

void Map2D::fill(std::string_view name, int column, int row, const spatial2d::CellGrid2D& grid, const GridOptions& options) {
    Layer2D& layer = requireTileLayer(name);
    std::vector<std::uint32_t> gids;
    gids.reserve(grid.getValues().size());
    for (int y = 0; y < grid.getHeight(); ++y) {
        for (int x = 0; x < grid.getWidth(); ++x) {
            layer.requireCell(column + x, row + y);
            gids.push_back(requireTile(grid[{x, y}], options.firstGid));
        }
    }

    std::size_t index = 0;
    for (int y = 0; y < grid.getHeight(); ++y) {
        for (int x = 0; x < grid.getWidth(); ++x) {
            layer.setGid(column + x, row + y, gids[index++]);
        }
    }

    recordChange(Change::Kind::Cells, layer.id, column, row, grid.getWidth(), grid.getHeight());
}

void Map2D::setChunk(std::string_view name, int column, int row, const spatial2d::CellGrid2D& grid, const GridOptions& options) {
    Layer2D& layer = requireTileLayer(name);

    if (!infinite) {
        throw std::invalid_argument("Only the tile layers of an infinite map have chunks.");
    }

    if (!Layer2D::isChunkInReach(column, row, grid.getWidth(), grid.getHeight())) {
        throw std::invalid_argument("The chunk at " + std::to_string(column) + ", " + std::to_string(row) + " reaches farther than " + std::to_string(Layer2D::kMaxChunkReach) + " cells from the origin.");
    }

    Layer2D::Chunk chunk{.x = column, .y = row, .width = grid.getWidth(), .height = grid.getHeight()};
    for (const std::int32_t value : grid.getValues()) {
        chunk.gids.push_back(requireTile(value, options.firstGid));
    }

    // The cells that the chunk before it held past its own change too.
    int columns = chunk.width;
    int rows = chunk.height;
    const auto replaced = std::ranges::find_if(layer.chunks, [column, row](const Layer2D::Chunk& existing) { return existing.x == column && existing.y == row; });
    if (replaced != layer.chunks.end()) {
        columns = std::max(columns, replaced->width);
        rows = std::max(rows, replaced->height);
        layer.chunks.erase(replaced);
    }

    for (Layer2D::Chunk& other : layer.chunks) {
        clearCovered(other, chunk);
    }

    std::erase_if(layer.chunks, [&chunk](const Layer2D::Chunk& other) { return other.x >= chunk.x && other.y >= chunk.y && other.x + other.width <= chunk.x + chunk.width && other.y + other.height <= chunk.y + chunk.height; });

    // A cell belongs to the first chunk that holds it, so the new chunk goes before those that keep an empty part under it.
    layer.chunks.insert(layer.chunks.begin(), std::move(chunk));
    recordChange(Change::Kind::Cells, layer.id, column, row, columns, rows);
}

void Map2D::clearCovered(Layer2D::Chunk& chunk, const Layer2D::Chunk& cover) {
    const int left = std::max(chunk.x, cover.x);
    const int right = std::min(chunk.x + chunk.width, cover.x + cover.width);
    const int bottom = std::min(chunk.y + chunk.height, cover.y + cover.height);
    for (int row = std::max(chunk.y, cover.y); row < bottom; ++row) {
        for (int column = left; column < right; ++column) {
            chunk.gids[static_cast<std::size_t>((row - chunk.y) * chunk.width + (column - chunk.x))] = 0;
        }
    }
}

void Map2D::removeChunk(std::string_view name, int column, int row) {
    Layer2D& layer = requireTileLayer(name);
    if (!infinite) {
        throw std::invalid_argument("Only the tile layers of an infinite map have chunks.");
    }

    const auto found = std::ranges::find_if(layer.chunks, [column, row](const Layer2D::Chunk& chunk) { return chunk.x == column && chunk.y == row; });
    if (found == layer.chunks.end()) {
        return;
    }

    const Layer2D::Chunk removed = std::move(*found);
    layer.chunks.erase(found);
    recordChange(Change::Kind::Cells, layer.id, removed.x, removed.y, removed.width, removed.height);
}

// The colors of a tile stand from its top edge around to its top left corner. The diagonal flag swaps the axes of the tile before the others mirror it.
std::array<std::uint8_t, 8> Map2D::turnColors(const std::array<std::uint8_t, 8>& colors, std::uint32_t gid) noexcept {
    constexpr std::array<std::array<int, 2>, 8> kPlaces{{{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}}};
    std::array<std::uint8_t, 8> turned{};
    for (std::size_t index = 0; index < colors.size(); ++index) {
        std::array<int, 2> place = kPlaces[index];
        if ((gid & kFlipDiagonal) != 0) {
            std::swap(place[0], place[1]);
        }

        place[0] = (gid & kFlipHorizontal) != 0 ? -place[0] : place[0];
        place[1] = (gid & kFlipVertical) != 0 ? -place[1] : place[1];
        turned[static_cast<std::size_t>(std::ranges::find(kPlaces, place) - kPlaces.begin())] = colors[index];
    }

    return turned;
}

std::uint32_t Map2D::pickVariant(const Tileset2D& tileset, std::span<const std::uint32_t> variants, int column, int row, std::uint64_t seed) {
    std::vector<float> weights;
    weights.reserve(variants.size());
    for (const std::uint32_t variant : variants) {
        const Tile2D* tile = tileset.findTile(variant);
        weights.push_back(tile != nullptr ? tile->probability : 1.0F);
    }

    // Tiles that all have the probability 0 leave nothing to choose by, so the first one stands for them.
    if (std::ranges::none_of(weights, [](float weight) { return weight > 0.0F; })) {
        return variants.front();
    }

    core::Fnv1a<std::uint64_t> hash;
    hash.mix(seed);
    hash.mix(std::uint64_t{static_cast<std::uint32_t>(column)} << 32U | static_cast<std::uint32_t>(row));
    return variants[math::Random(hash.getValue()).weightedIndex(weights)];
}

void Map2D::paintTerrain(std::string_view name, std::string_view wangSet, int column, int row, int color) {
    paintTerrain(name, wangSet, column, row, color, PaintOptions{});
}

// The cell takes the color on every corner and edge, its neighbors on the corners and edges they share with it, and each of the nine cells takes the tile of the set whose colors match the most, among the corners for a corner set, the edges for an edge set and both for a mixed one.
void Map2D::paintTerrain(std::string_view name, std::string_view wangSet, int column, int row, int color, const PaintOptions& options) {
    Layer2D& layer = requireTileLayer(name);
    const TilesetReference* owner = nullptr;
    const WangSet2D* set = nullptr;
    for (const TilesetReference& reference : tilesets) {
        for (const WangSet2D& candidate : reference.tileset->wangSets) {
            if (candidate.name == wangSet) {
                owner = &reference;
                set = &candidate;
            }
        }
    }

    if (set == nullptr) {
        throw std::invalid_argument("No tileset of the map has the Wang set \"" + std::string(wangSet) + "\".");
    }

    if (color < 0 || static_cast<std::size_t>(color) > set->colors.size()) {
        throw std::invalid_argument("The Wang set \"" + std::string(wangSet) + "\" has the colors 1 to " + std::to_string(set->colors.size()) + ", and 0 erases.");
    }

    const bool corners = set->kind != WangSet2D::Kind::Edge;
    const bool edges = set->kind != WangSet2D::Kind::Corner;
    std::vector<std::uint32_t> variants;
    const auto paintedVertex = [column, row](int x, int y) { return (x == column || x == column + 1) && (y == row || y == row + 1); };

    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            const int x = column + dx;
            const int y = row + dy;
            if (!layer.contains(x, y)) {
                continue;
            }

            const bool center = dx == 0 && dy == 0;
            bool inSet = false;
            std::array<std::uint8_t, 8> wang{};
            const std::uint32_t held = layer.getGid(x, y);
            const std::uint32_t gid = tileId(held);
            if (gid >= owner->firstGid) {
                const auto known = std::ranges::find(set->tiles, gid - owner->firstGid, &WangSet2D::Tile::tileId);
                if (known != set->tiles.end()) {
                    wang = turnColors(known->wangId, held);
                    inSet = true;
                }
            }

            const std::array<std::uint8_t, 8> before = wang;
            const auto value = static_cast<std::uint8_t>(color);
            if (corners) {
                const std::array<std::pair<int, std::array<int, 2>>, 4> vertices{{{1, {x + 1, y}}, {3, {x + 1, y + 1}}, {5, {x, y + 1}}, {7, {x, y}}}};
                for (const auto& [index, vertex] : vertices) {
                    if (paintedVertex(vertex[0], vertex[1])) {
                        wang[static_cast<std::size_t>(index)] = value;
                    }
                }
            }

            if (edges) {
                const std::array<std::pair<int, bool>, 4> shared{{{0, center || (dx == 0 && dy == 1)}, {2, center || (dx == -1 && dy == 0)}, {4, center || (dx == 0 && dy == -1)}, {6, center || (dx == 1 && dy == 0)}}};
                for (const auto& [index, touches] : shared) {
                    if (touches) {
                        wang[static_cast<std::size_t>(index)] = value;
                    }
                }
            }

            // A neighbor that shares nothing with the paint keeps its tile, also one outside the set, and so does a variant that already has the colors.
            if (wang == before && (inSet || !center)) {
                continue;
            }

            variants.clear();
            int best = -1;
            for (const WangSet2D::Tile& tile : set->tiles) {
                int score = 0;
                for (std::size_t index = 0; index < 8; ++index) {
                    const bool counted = index % 2 == 1 ? corners : edges;
                    score += counted && tile.wangId[index] == wang[index] ? 1 : 0;
                }

                if (score > best) {
                    best = score;
                    variants.clear();
                }
                if (score == best) {
                    variants.push_back(tile.tileId);
                }
            }

            const bool empty = std::ranges::all_of(wang, [](std::uint8_t entry) { return entry == 0; });
            setTile(name, x, y, empty || variants.empty() ? 0U : owner->firstGid + pickVariant(*owner->tileset, variants, x, y, options.seed));
        }
    }
}

core::Json Map2D::toJson(std::string_view file) const {
    return MapWriter2D::write(*this, file);
}

void Map2D::forEachObject(std::string_view layer, const ObjectVisitor& visit) const {
    MapQuery2D(*this).forEachObject(layer, [&](const Object2D& object, math::Vec2 offset) { visit(object, objectToWorld(object.position) + offset); });
}

math::Vec2 Map2D::getCellAnchor(int column, int row) const noexcept {
    const math::Vec2 cell = cellToWorld(column, row);
    if (orientation == Orientation::Isometric) {
        return {cell.x - tileSize.x * 0.5F, cell.y + tileSize.y};
    }

    if (orientation == Orientation::Oblique) {
        return cellToWorld(column, row + 1);
    }

    return {cell.x, cell.y + tileSize.y};
}

math::Vec2 Map2D::drawSize(const Tileset2D& tileset, math::Rect2D source, math::Vec2 grid) noexcept {
    if (!tileset.renderGridSize) {
        return source.getSize();
    }

    if (!tileset.preserveAspect) {
        return grid;
    }

    const float scale = std::min(grid.x / source.width, grid.y / source.height);
    return source.getSize() * scale;
}

Map2D::PlacedTile Map2D::placeTile(const Tileset2D& tileset, std::uint32_t localId, std::uint32_t gid, math::Vec2 anchor) const {
    const math::Rect2D source = tileset.getSource(localId);
    const math::Vec2 imageSize = drawSize(tileset, source, tileSize);
    const math::Vec2 scale{imageSize.x / source.width, imageSize.y / source.height};

    // The diagonal flag of a hexagonal map turns the tile by 60 degrees instead of mirroring it.
    const bool hexagonal = orientation == Orientation::Hexagonal;
    const std::uint32_t flips = gid & (hexagonal ? kFlipHorizontal | kFlipVertical : kFlipHorizontal | kFlipVertical | kFlipDiagonal);
    float rotation = 0.0F;
    if (hexagonal) {
        rotation += (gid & kFlipDiagonal) != 0 ? math::Math::kTau / 6.0F : 0.0F;
        rotation += (gid & kRotateHexagonal) != 0 ? math::Math::kTau / 3.0F : 0.0F;
    }

    const math::Vec2 footprint = (flips & kFlipDiagonal) != 0 ? math::Vec2{imageSize.y, imageSize.x} : imageSize;
    const math::Vec2 topLeft = anchor + math::Vec2{0.0F, -footprint.y} + tileset.tileOffset * scale;
    return {
        .source = source,
        .center = topLeft + footprint * 0.5F,
        .size = footprint,
        .imageSize = imageSize,
        .scale = scale,
        .flips = flips,
        .rotation = rotation,
    };
}

// Tiled mirrors the image across its diagonal first, then across its axes, and turns it last.
math::Vec2 Map2D::PlacedTile::toMap(math::Vec2 point) const noexcept {
    math::Vec2 result = point * scale;
    if ((flips & kFlipDiagonal) != 0) {
        result = {result.y, result.x};
    }

    if ((flips & kFlipHorizontal) != 0) {
        result.x = size.x - result.x;
    }

    if ((flips & kFlipVertical) != 0) {
        result.y = size.y - result.y;
    }

    // A tile that does not turn keeps its points exact, so the outlines of neighboring cells still meet.
    result += center - size * 0.5F;
    return rotation == 0.0F ? result : MapQuery2D::rotateAround(result, center, rotation);
}

} // namespace haylen::tiled
