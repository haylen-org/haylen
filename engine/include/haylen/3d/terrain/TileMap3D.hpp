#pragma once

#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/procedural/TileGrid3D.hpp"
#include "haylen/3d/spatial/Cell3D.hpp"
#include "haylen/3d/terrain/TileOrientation3D.hpp"
#include "haylen/3d/terrain/Tileset3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
class JsonReader;
}

namespace haylen::navigation3d {
class SourceGeometry3D;
}

namespace haylen::terrain3d {

// The tiles of a tileset laid out in the cells of a grid without bounds, such as the rooms of a dungeon or what players build out of blocks, each in one of 24 orientations. Only the chunks of cells that hold tiles take memory. The cell `(0, 0, 0)` has its lowest corner at the origin of the map, which a transform places in the world, and a tile stands on the middle of the floor of its cell and turns around the center of the cell. The `tileMap3d` component draws a map and collides with it, and shows every change in its next frame.
class TileMap3D final : public std::enable_shared_from_this<TileMap3D> {
  public:
    // The cells along each side of a chunk, the most chunks of a map and the farthest a cell lies from the first one along each axis.
    static constexpr int kChunkCells = 16;
    static constexpr std::size_t kMaxChunks = std::size_t{1} << 14;
    static constexpr int kMaxCoordinate = spatial3d::Cell3D::kMaxCoordinate;

    // What a cell holds: the number of a tile of the tileset and how it stands, or `kEmpty`.
    struct Tile {
        static constexpr std::int32_t kEmpty = procedural3d::TileGrid3D::kEmpty;

        std::int32_t tile = kEmpty;
        TileOrientation3D orientation{};

        [[nodiscard]] bool operator==(const Tile&) const noexcept = default;
    };

    // A cell with its tile.
    struct Entry {
        spatial3d::Cell3D cell{};
        Tile tile{};
    };

    // A box of cells, from the one of its smallest `x`, `y` and `z`, with its cells along each axis.
    struct Region {
        spatial3d::Cell3D corner{};
        int width = 0;
        int height = 0;
        int depth = 0;
    };

    // The most cells of a region that a call reads or writes.
    static constexpr std::size_t kMaxRegionCells = procedural3d::TileGrid3D::kMaxCells;

    // Where a ray enters a cell that holds a tile: the cell, the side of the cell that it enters through as the map sees it, the empty or full cell at that side, such as where a person puts the next block, and the point, the normal of the side, the distance and the fraction of the ray, in the world.
    struct Hit {
        spatial3d::Cell3D cell{};
        TileOrientation3D::Direction side = TileOrientation3D::Direction::Up;
        spatial3d::Cell3D neighbor{};
        math::Vec3 point{};
        math::Vec3 normal{};
        float distance = 0.0F;
        float fraction = 0.0F;
    };

    // The place of a chunk in a grid of chunks, in whose order everything that a map makes comes out, so two maps with the same cells make the same.
    struct ChunkPlace {
        int z = 0;
        int y = 0;
        int x = 0;

        [[nodiscard]] auto operator<=>(const ChunkPlace&) const noexcept = default;
    };

    // A chunk of cells: how many of them hold a tile and the revision of the map at its last change.
    class Chunk final {
      public:
        [[nodiscard]] std::size_t getCount() const noexcept {
            return count;
        }
        [[nodiscard]] std::uint64_t getRevision() const noexcept {
            return revision;
        }

      private:
        friend class TileMap3D;

        // Each number holds the tile plus one and its orientation, or 0 for an empty cell.
        std::vector<std::uint32_t> cells{};
        std::size_t count = 0;
        std::uint64_t revision = 0;
    };

    static void describe(core::TypeBuilder<TileMap3D>& type);

    // Starts empty with cells of the size in meters. Throws `std::invalid_argument` without a tileset and for a size that is not finite or not above 0.
    explicit TileMap3D(std::shared_ptr<Tileset3D> tileset, math::Vec3 cellSize = {1.0F, 1.0F, 1.0F});

    [[nodiscard]] const std::shared_ptr<Tileset3D>& getTileset() const noexcept {
        return tiles;
    }
    [[nodiscard]] math::Vec3 getCellSize() const noexcept {
        return cellSize;
    }

    // The place of the map in the world, which the component of the map keeps at its node. Throws `std::invalid_argument` for a matrix that is not affine and finite. A map that its transform flattens, such as one that grows from nothing, meets no ray.
    [[nodiscard]] const math::Mat4& getTransform() const noexcept {
        return transform;
    }
    void setTransform(const math::Mat4& value);

    // The tile of a cell, empty for a cell that no chunk holds.
    [[nodiscard]] Tile getTile(const spatial3d::Cell3D& cell) const noexcept;

    // Puts a tile into a cell or empties it. Throws `std::out_of_range` for a number that the tileset lacks and `std::invalid_argument` for a cell past `kMaxCoordinate` and for more chunks than `kMaxChunks`, and changes nothing then.
    void setTile(const spatial3d::Cell3D& cell, const Tile& tile);

    // Fills every cell of the box between two corners, both of them included, or empties it. Throws as `setTile` does.
    void fill(const spatial3d::Cell3D& corner, const spatial3d::Cell3D& opposite, const Tile& tile);

    // Copies the tiles of every cell of a region, the empty ones too, along `x` first, then along `y` and then along `z`, the order that `writeCells` takes them back in, such as to keep a room before it changes. Throws `std::invalid_argument` for a region without cells, with more than `kMaxRegionCells` or past `kMaxCoordinate`. A caller that reads in every frame hands over the same list, whose storage the read reuses.
    [[nodiscard]] std::vector<Tile> readCells(const Region& region) const;
    void readCells(const Region& region, std::vector<Tile>& cells) const;

    // Writes the tiles of every cell of a region, where an empty one empties its cell. Throws as `readCells` and `setTile` do and `std::invalid_argument` for another count of tiles, and changes nothing then.
    void writeCells(const Region& region, std::span<const Tile> cells);

    // Takes every cell of a grid, the empty ones too, with its first cell at the corner, such as the building that `procedural3d::WaveFunctionCollapse3D` made. Each tile stands as `procedural3d::TileGrid3D::getTransforms` places it. Throws as `setTile` does.
    void setTiles(const procedural3d::TileGrid3D& grid, const spatial3d::Cell3D& corner);
    void clear();

    // Takes the tileset, the size of the cells and every cell of another map and stays at its transform. Every revision grows, so whatever follows the map takes it again.
    void assign(const TileMap3D& other);

    // How many cells hold a tile, and the lowest and the highest cell of the box around them, or nothing for an empty map.
    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] std::optional<std::pair<spatial3d::Cell3D, spatial3d::Cell3D>> getExtent() const;

    // Grows with every change of a cell.
    [[nodiscard]] std::uint64_t getRevision() const noexcept {
        return revision;
    }

    // The chunks that hold tiles, and the full cells of one, along `x` first, then along `y` and then along `z`.
    [[nodiscard]] const std::map<ChunkPlace, Chunk>& getChunks() const noexcept {
        return chunks;
    }
    [[nodiscard]] std::vector<Entry> getEntries(const ChunkPlace& place) const;

    // The lowest corner of a chunk in the space of the map.
    [[nodiscard]] math::Vec3 getCorner(const ChunkPlace& place) const noexcept;

    // Where the space of a tile lies in the space of the map when the tile stands in the cell.
    [[nodiscard]] math::Mat4 getPlacement(const spatial3d::Cell3D& cell, const TileOrientation3D& orientation) const noexcept;

    // The cell around a point of the world, and the center of a cell in the world. The first throws `std::invalid_argument` for a point that is not finite or lies past `kMaxCoordinate` cells and for a map that its transform flattens.
    [[nodiscard]] spatial3d::Cell3D getCell(math::Vec3 point) const;
    [[nodiscard]] math::Vec3 getCenter(const spatial3d::Cell3D& cell) const noexcept;

    // The first full cell that a ray of the world enters, whatever the shape of its tile, or nothing. A ray that starts inside one hits it at once, through the side that it comes from. Throws `std::invalid_argument` for a ray that is not finite or has no direction.
    [[nodiscard]] std::optional<Hit> raycast(const math::Ray3D& ray) const;

    // Adds the triangles of every navigable tile where it lies in the world, each with the area of its tile. Throws as `Tileset3D::getNavigationSurface` and `navigation3d::SourceGeometry3D::addMesh` do.
    void addTo(navigation3d::SourceGeometry3D& geometry) const;

    // Writes the size of the cells, the names of the tiles that the cells hold and the cells, as runs along `x` of six numbers each: the first cell, how many cells follow it with itself among them, the place of the tile among the names and the number of the orientation. The function `restore` reads such an object in place of every cell. It throws with a sentence that names the key for a value that does not suit it and for a name that the tileset lacks, and changes nothing then.
    [[nodiscard]] core::Json save() const;
    void restore(const core::JsonReader& reader);

    // The keys of what `save` writes.
    static constexpr std::array<std::string_view, 3> kKeys{"cellSize", "tiles", "runs"};

  private:
    static constexpr std::size_t kChunkSize = static_cast<std::size_t>(kChunkCells) * kChunkCells * kChunkCells;
    static constexpr std::size_t kRunNumbers = 6;

    [[nodiscard]] static ChunkPlace getChunkPlace(const spatial3d::Cell3D& cell) noexcept;
    [[nodiscard]] static std::size_t getIndex(const spatial3d::Cell3D& cell) noexcept;
    [[nodiscard]] static std::uint32_t pack(const Tile& tile) noexcept;
    [[nodiscard]] static Tile unpack(std::uint32_t value) noexcept;
    static void checkCell(const spatial3d::Cell3D& cell);
    static void checkCellSize(math::Vec3 value);

    // Refuses a region without cells, with too many or past the last cell, and returns its highest cell.
    static spatial3d::Cell3D checkRegion(const Region& region);
    void checkTile(const Tile& tile) const;

    // Refuses a box whose chunks do not fit into the map next to those that it has.
    void checkRoom(const spatial3d::Cell3D& lowest, const spatial3d::Cell3D& highest) const;
    [[nodiscard]] static bool contains(const ChunkPlace& first, const ChunkPlace& last, const ChunkPlace& place) noexcept;

    // Writes a cell that was checked, making its chunk or letting go of it once it is empty.
    void write(const spatial3d::Cell3D& cell, std::uint32_t value);

    // Reads the six numbers of a run from the place of the first one.
    [[nodiscard]] static std::array<std::int32_t, kRunNumbers> readRun(const core::JsonReader& runs, std::size_t first);

    // The part of a ray that lies in a chunk: the distances where it enters and leaves it, and the axis that it enters along, or `kInside` when it starts there.
    struct Crossing {
        ChunkPlace place{};
        float start = 0.0F;
        float end = 0.0F;
        int axis = kInside;
    };
    static constexpr int kInside = -1;

    // Cuts a ray in the space of the cells with a chunk, and follows it there to the first full cell. The numbers of an axis are those of `x`, `y` and `z` in turn.
    [[nodiscard]] static std::optional<Crossing> cross(const ChunkPlace& place, const std::array<float, 3>& origin, const std::array<float, 3>& direction, float length) noexcept;
    [[nodiscard]] std::optional<Hit> follow(const Crossing& crossing, const std::array<float, 3>& origin, const std::array<float, 3>& direction) const;

    std::shared_ptr<Tileset3D> tiles;
    math::Vec3 cellSize;
    math::Mat4 transform = math::Mat4::identity();
    std::optional<math::Mat4> inverse = math::Mat4::identity();
    std::map<ChunkPlace, Chunk> chunks;
    std::uint64_t revision = 1;
};

} // namespace haylen::terrain3d
