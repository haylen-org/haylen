#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/spatial/Stagger2D.hpp"
#include "haylen/2d/tiled/Layer2D.hpp"
#include "haylen/2d/tiled/Properties2D.hpp"
#include "haylen/2d/tiled/PropertyTypes2D.hpp"
#include "haylen/2d/tiled/Tileset2D.hpp"
#include "haylen/assets/SharedAsset.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::core {
template <typename T> class TypeBuilder;
}

namespace haylen::spatial2d {
class CellGrid2D;
}

namespace haylen::tiled {

// A Tiled map in the current JSON format, with external tilesets and templates already merged in. Its methods edit it at run time and record each edit as a change with a growing revision, so what follows the map, such as its drawing and its collision, catches up with only what changed.
class Map2D final : public assets::SharedAsset<Map2D> {
  public:
    // The most cells of a finite map and of one layer, 64 MiB of tile ids.
    static constexpr std::int64_t kMaxCells = std::int64_t{1} << 24;

    // The most cells of all the tile layers and chunks of a map together, 256 MiB of tile ids, so compressed data that claims more never fills the memory.
    static constexpr std::int64_t kMaxTotalCells = std::int64_t{1} << 26;

    // The most levels that group layers and lists of properties nest, so the code that walks them never runs out of stack.
    static constexpr int kMaxNesting = 64;

    enum class Orientation : std::uint8_t {
        Orthogonal,
        Isometric,
        Staggered,
        Hexagonal,
        Oblique,
    };

    enum class RenderOrder : std::uint8_t {
        RightDown,
        RightUp,
        LeftDown,
        LeftUp,
    };

    struct TilesetReference {
        std::uint32_t firstGid = 0;
        std::shared_ptr<Tileset2D> tileset;
    };

    // An image the map needs, with the color that Tiled treats as transparent in it.
    struct Image {
        std::string path;
        std::optional<math::Color> transparentColor;

        // Whether the image holds tiles that touch each other, whose smaller copies would mix the colors of neighbors.
        bool tilesTouch = false;
    };

    // What one edit changed: the cells of a rectangle of a tile layer, a layer that joined the map or whose objects changed as a whole, or a layer that left it.
    struct Change {
        enum class Kind : std::uint8_t {
            Cells,
            Layer,
            Removed,
        };

        std::uint64_t revision = 0;
        Kind kind = Kind::Cells;
        std::uint32_t layer = 0;
        int column = 0;
        int row = 0;
        int width = 0;
        int height = 0;
    };

    // Where the tile of a cell draws: the part of its tileset image, the center and size of the area it covers once flipped, the size its image draws at, the scale from the pixels of the image to that size, which Tiled applies to tile offsets and collision shapes as well, the flips that mirror its image, as the flags of a global tile id, and the turn around its center that follows them, which only the tiles of hexagonal maps have.
    struct PlacedTile {
        // Returns where the map draws a point of the image, given in its pixels.
        [[nodiscard]] math::Vec2 toMap(math::Vec2 point) const noexcept;

        math::Rect2D source{};
        math::Vec2 center{};
        math::Vec2 size{};
        math::Vec2 imageSize{};
        math::Vec2 scale{};
        std::uint32_t flips = 0;
        float rotation = 0.0F;
    };

    using FileReader = std::function<core::Json(const std::string& path)>;
    using TextureLoader = std::function<graphics::Texture(const std::string& path)>;
    using ObjectVisitor = std::function<void(const Object2D& object, math::Vec2 position)>;

    // The most changes a map keeps, half of which it lets go once it is full, so what falls further behind builds everything again.
    static constexpr std::size_t kMaxChanges = 4096;

    static constexpr std::uint32_t kFlipHorizontal = 0x80000000U;
    static constexpr std::uint32_t kFlipVertical = 0x40000000U;
    static constexpr std::uint32_t kFlipDiagonal = 0x20000000U;
    static constexpr std::uint32_t kRotateHexagonal = 0x10000000U;
    static constexpr std::uint32_t kFlagMask = 0xF0000000U;

    // Returns the tile id of a global tile id without its flip flags.
    [[nodiscard]] static constexpr std::uint32_t tileId(std::uint32_t gid) noexcept {
        return gid & ~kFlagMask;
    }

    // Describes the map to the type registry as the type `Map2D`, by which the services of the engine hand the maps of plugins to each other.
    static void describe(core::TypeBuilder<Map2D>& type);

    // Parses a map stored at `file` inside the package content folder. The reader loads external tilesets and templates by their resolved path.
    [[nodiscard]] static Map2D parse(const core::Json& document, std::string_view file, const FileReader& read);

    // Lists every image the map needs once, resolved against the package content folder.
    [[nodiscard]] std::vector<Image> getImages() const;

    // Hands every tileset, tile and image layer its texture.
    void attachTextures(const TextureLoader& load);

    // Fills in the members of the classes of the project that the map, its layers, objects, tilesets, tiles and Wang sets and their class values leave at their defaults.
    void applyPropertyTypes(const PropertyTypes2D& types);

    // Finds the tileset that holds a global tile id, ignoring its flip flags, or returns null when no tileset holds it.
    [[nodiscard]] const TilesetReference* findTileset(std::uint32_t gid) const noexcept;

    // Finds the first layer of a name, groups depth first, or the first one of a kind, since layers of different kinds may share a name. Returns null when the map has none.
    [[nodiscard]] const Layer2D* findLayer(std::string_view name) const noexcept;
    [[nodiscard]] Layer2D* findLayer(std::string_view name) noexcept;
    [[nodiscard]] const Layer2D* findLayer(std::string_view name, Layer2D::Kind kind) const noexcept;
    [[nodiscard]] Layer2D* findLayer(std::string_view name, Layer2D::Kind kind) noexcept;
    [[nodiscard]] const Layer2D* findLayerById(std::uint32_t id) const noexcept;

    // Reads and writes the global tile id of a cell of a tile layer, where 0 is an empty cell. Throws `std::invalid_argument` for a layer that is no tile layer of the map and for a tile that no tileset of the map holds.
    [[nodiscard]] std::uint32_t getTile(std::string_view layer, int column, int row) const;
    void setTile(std::string_view layer, int column, int row, std::uint32_t gid);
    void setLayerVisible(std::string_view layer, bool visible);

    // Returns the first global tile id after those of the tilesets the map has, which the next tileset takes.
    [[nodiscard]] std::uint32_t getNextFirstGid() const noexcept;

    // Builds the map at run time: a tileset joins after the tilesets the map has and returns its first global tile id, a layer joins on top with a new id and, for tile layers of finite maps, the size of the map, and a layer of the top level leaves with the layers it groups.
    std::uint32_t addTileset(std::shared_ptr<Tileset2D> tileset);
    Layer2D& addLayer(Layer2D layer);
    void removeLayer(std::string_view name);

    // The global tile id of the value 0 of a grid.
    struct GridOptions {
        std::uint32_t firstGid = 1;
    };

    // Sets the cells of a rectangle of a tile layer from a grid, whose top left cell goes to the column and the row, where each value plus `firstGid` becomes the global tile id of its cell and negative values leave cells empty. A tile that no tileset holds or a cell outside the layer throws before any cell changes. A chunk of an infinite map replaces the chunk that starts at the same cell and takes the cells it covers from the others, and removing a chunk where none starts changes nothing.
    void fill(std::string_view layer, int column, int row, const spatial2d::CellGrid2D& grid, const GridOptions& options = kDefaultGridOptions);
    void setChunk(std::string_view layer, int column, int row, const spatial2d::CellGrid2D& grid, const GridOptions& options = kDefaultGridOptions);
    void removeChunk(std::string_view layer, int column, int row);

    // The seed gives another mix of the tiles that match a cell alike.
    struct PaintOptions {
        std::uint64_t seed = 0;
    };

    // Paints the terrain color of a Wang set, counted from 1 or 0 to erase, on a cell, and gives the cell and its eight neighbors the tiles of the set whose corners and edges match their new colors best. Among tiles that match alike the cell and the seed pick one by the probabilities of the tiles, so a set with variants paints them mixed and the same paint gives the same tiles. A flipped or turned tile counts with the colors that it shows. A cell whose colors stay the same keeps its tile. The painted cell alone also loses a tile outside the set, even when it is erased.
    void paintTerrain(std::string_view layer, std::string_view wangSet, int column, int row, int color);
    void paintTerrain(std::string_view layer, std::string_view wangSet, int column, int row, int color, const PaintOptions& options);

    // Describes the map as the Tiled JSON of a file at the package path, which the loader and the Tiled editor read back.
    [[nodiscard]] core::Json toJson(std::string_view file) const;

    // Visits the objects of the named object layer, or of every object layer when the name is empty, in map order. The position is the object origin in world coordinates, including the offsets of its layer and groups.
    void forEachObject(std::string_view layer, const ObjectVisitor& visit) const;

    // Visits the cells of a tile layer that hold a tile in the order the map renders them, calling `visit(column, row, gid)`.
    template <typename Visit> void forEachCell(const Layer2D& layer, Visit&& visit) const;

    // Cells from the column `left` and the row `top` up to `right` and `bottom`, which lie outside.
    struct CellArea {
        int left = 0;
        int top = 0;
        int right = 0;
        int bottom = 0;
    };

    // Visits the cells of an area alone, in the same order, so what follows a change of a few cells never walks the whole layer.
    template <typename Visit> void forEachCell(const Layer2D& layer, const CellArea& area, Visit&& visit) const;

    // Returns the bottom-left corner where a cell places its tile image.
    [[nodiscard]] math::Vec2 getCellAnchor(int column, int row) const noexcept;

    // Places a tile of a tileset with its global tile id, flip flags included, on the corner that `getCellAnchor` gives.
    [[nodiscard]] PlacedTile placeTile(const Tileset2D& tileset, std::uint32_t localId, std::uint32_t gid, math::Vec2 anchor) const;

    [[nodiscard]] std::uint64_t getRevision() const noexcept {
        return revision;
    }

    // Returns the changes after a revision, oldest first, or nothing when the map no longer keeps all of them, so the caller builds everything again.
    [[nodiscard]] std::optional<std::span<const Change>> getChangesSince(std::uint64_t since) const noexcept;

    // Records an edit with the next revision. Code that changes the fields of the map directly records what it changed, so what follows the map catches up.
    void recordChange(Change::Kind kind, std::uint32_t layer, int column = 0, int row = 0, int columns = 0, int rows = 0);

    // Converts between tile cells and world positions. The world position of a cell is its top-left corner, or the top corner of the diamond on isometric maps.
    [[nodiscard]] math::Vec2 cellToWorld(int column, int row) const noexcept;
    [[nodiscard]] std::array<int, 2> worldToCell(math::Vec2 position) const noexcept;

    // Converts object coordinates to world positions, which differ on isometric maps and on skewed oblique maps.
    [[nodiscard]] math::Vec2 objectToWorld(math::Vec2 position) const noexcept;

    // Returns the area the map grid covers in world coordinates, which starts left of or above the origin on oblique maps with a negative skew.
    [[nodiscard]] math::Rect2D getPixelBounds() const noexcept;

    std::string path;
    std::string type;
    Orientation orientation = Orientation::Orthogonal;
    RenderOrder renderOrder = RenderOrder::RightDown;
    int width = 0;
    int height = 0;
    math::Vec2 tileSize{};
    bool infinite = false;
    int hexSideLength = 0;
    spatial2d::Stagger2D::Axis staggerAxis = spatial2d::Stagger2D::Axis::Y;
    spatial2d::Stagger2D::Index staggerIndex = spatial2d::Stagger2D::Index::Odd;
    math::Vec2 skew{};
    math::Vec2 parallaxOrigin{};
    std::optional<math::Color> backgroundColor;
    Properties2D properties;
    std::vector<TilesetReference> tilesets;
    std::vector<Layer2D> layers;

  private:
    static const GridOptions kDefaultGridOptions;

    [[nodiscard]] static int positiveModulo(int value, int divisor) noexcept;

    // Size a tile covers when drawn, which is its image size or the map grid when the tileset asks for grid sized tiles.
    [[nodiscard]] static math::Vec2 drawSize(const Tileset2D& tileset, math::Rect2D source, math::Vec2 grid) noexcept;
    [[nodiscard]] static const Layer2D* findLayerIn(const std::vector<Layer2D>& layers, std::uint32_t id) noexcept;

    [[nodiscard]] Layer2D& requireTileLayer(std::string_view name);
    [[nodiscard]] std::uint32_t requireTile(std::int32_t value, std::uint32_t firstGid) const;
    [[nodiscard]] std::uint32_t nextLayerId() const noexcept;
    void recordRemoved(const Layer2D& layer);

    // Empties the cells of a chunk that another chunk covers.
    static void clearCovered(Layer2D::Chunk& chunk, const Layer2D::Chunk& cover);

    // The colors of a tile as its flags turn it.
    [[nodiscard]] static std::array<std::uint8_t, 8> turnColors(const std::array<std::uint8_t, 8>& colors, std::uint32_t gid) noexcept;

    // The tile of a cell among tiles that match it alike, by their probabilities.
    [[nodiscard]] static std::uint32_t pickVariant(const Tileset2D& tileset, std::span<const std::uint32_t> variants, int column, int row, std::uint64_t seed);
    static void collectImages(const Layer2D& layer, std::vector<Image>& images);
    static void attachLayer(Layer2D& layer, const TextureLoader& load);
    static void applyToLayer(Layer2D& layer, const PropertyTypes2D& types);

    // Searches groups depth first, for a layer of any kind without `kind`, and keeps the constness of the layers it walks.
    template <typename Layers> [[nodiscard]] static auto findIn(Layers& candidates, std::string_view name, std::optional<Layer2D::Kind> kind) noexcept -> decltype(&candidates.front());

    std::vector<Change> changes;
    std::uint64_t revision = 0;
};

template <typename Visit> void Map2D::forEachCell(const Layer2D& layer, Visit&& visit) const {
    constexpr int kFirst = std::numeric_limits<int>::min();
    constexpr int kLast = std::numeric_limits<int>::max();
    forEachCell(layer, CellArea{.left = kFirst, .top = kFirst, .right = kLast, .bottom = kLast}, std::forward<Visit>(visit));
}

template <typename Visit> void Map2D::forEachCell(const Layer2D& layer, const CellArea& area, Visit&& visit) const {
    const bool reverseRows = renderOrder == RenderOrder::RightUp || renderOrder == RenderOrder::LeftUp;
    const bool reverseColumns = renderOrder == RenderOrder::LeftDown || renderOrder == RenderOrder::LeftUp;
    // clang-format off
    const auto visitGrid = [&](int left, int top, int columns, int rows, const std::vector<std::uint32_t>& gids) {
        const int firstRow = std::max(area.top, top) - top;
        const int firstColumn = std::max(area.left, left) - left;
        const int visitedRows = std::min(area.bottom, top + rows) - top - firstRow;
        const int visitedColumns = std::min(area.right, left + columns) - left - firstColumn;
        for (int step = 0; step < visitedRows; ++step) {
            const int row = firstRow + (reverseRows ? visitedRows - 1 - step : step);
            for (int across = 0; across < visitedColumns; ++across) {
                const int column = firstColumn + (reverseColumns ? visitedColumns - 1 - across : across);
                const std::uint32_t gid = gids[static_cast<std::size_t>(row * columns + column)];
                if (gid != 0) {
                    visit(left + column, top + row, gid);
                }
            }
        }
    };
    // clang-format on

    if (!layer.infinite) {
        visitGrid(0, 0, layer.width, layer.height, layer.gids);
        return;
    }

    std::vector<const Layer2D::Chunk*> chunks;
    for (const Layer2D::Chunk& chunk : layer.chunks) {
        if (chunk.x < area.right && chunk.y < area.bottom && chunk.x + chunk.width > area.left && chunk.y + chunk.height > area.top) {
            chunks.push_back(&chunk);
        }
    }

    std::sort(chunks.begin(), chunks.end(), [](const Layer2D::Chunk* lhs, const Layer2D::Chunk* rhs) { return lhs->y != rhs->y ? lhs->y < rhs->y : lhs->x < rhs->x; });

    for (const Layer2D::Chunk* chunk : chunks) {
        visitGrid(chunk->x, chunk->y, chunk->width, chunk->height, chunk->gids);
    }
}

} // namespace haylen::tiled

namespace haylen::core {

template <> struct EnumNames<haylen::tiled::Map2D::Orientation> : EnumTable<haylen::tiled::Map2D::Orientation> {
    static constexpr std::array<Entry, 5> kNames{{{"orthogonal", Value::Orthogonal}, {"isometric", Value::Isometric}, {"staggered", Value::Staggered}, {"hexagonal", Value::Hexagonal}, {"oblique", Value::Oblique}}};
};

template <> struct EnumNames<haylen::tiled::Map2D::RenderOrder> : EnumTable<haylen::tiled::Map2D::RenderOrder> {
    static constexpr std::array<Entry, 4> kNames{{{"rightDown", Value::RightDown}, {"rightUp", Value::RightUp}, {"leftDown", Value::LeftDown}, {"leftUp", Value::LeftUp}}};
};

template <> struct EnumNames<haylen::tiled::Map2D::Change::Kind> : EnumTable<haylen::tiled::Map2D::Change::Kind> {
    static constexpr std::array<Entry, 3> kNames{{{"cells", Value::Cells}, {"layer", Value::Layer}, {"removed", Value::Removed}}};
};

} // namespace haylen::core
