#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/terrain/Terrain3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::terrain3d {

// The level of detail of terrains, which picks the chunks of a quadtree that draw them for a viewer. A chunk splits into four while the viewer is closer to it than `lodDistance` times its side, and chunks that touch never differ by more than one level. The edges of a chunk that meet a coarser one, which `stitches` names, place their samples between the samples of the coarser chunk on its edge, so the chunks meet without cracks. Terrains that lie side by side as tiles of one grid share the samples of their edges and are picked together, so their chunks also meet without cracks. The selection keeps its storage between calls, so picking the same chunks again allocates nothing.
class TerrainLod3D final {
  public:
    struct Options {
        float lodDistance = 2.0F;
    };

    // A terrain at its place in a grid of tiles, whose sides all have the same resolution, size and chunk cells.
    struct Tile {
        const Terrain3D* terrain = nullptr;
        int column = 0;
        int row = 0;
    };

    // A chunk that draws: the tile of its terrain in the list of tiles, its level, where level 0 is the smallest, its place among the chunks of its level, the edges that meet a coarser chunk, its box in meters and the revision of its samples, which grows when an edit changes them.
    struct Chunk {
        std::size_t tile = 0;
        int level = 0;
        int column = 0;
        int row = 0;
        std::uint8_t stitches = 0;
        math::Box3D bounds{};
        std::uint32_t revision = 0;
    };

    // The edges of a chunk in `stitches`, at its smallest x, largest x, smallest z and largest z.
    static constexpr std::uint8_t kMinX = 1;
    static constexpr std::uint8_t kMaxX = 2;
    static constexpr std::uint8_t kMinZ = 4;
    static constexpr std::uint8_t kMaxZ = 8;

    // Picks the chunks for the viewer. Throws `std::invalid_argument` for a missing terrain, two tiles at one place, tiles that differ in resolution, size or chunk cells, or a distance that is not a finite number above zero.
    std::span<const Chunk> select(std::span<const Tile> tiles, math::Vec3 viewer, const Options& options);

    // The mesh of a chunk of the tiles it was picked from, with its positions in meters from its origin, normals and tangents that read the samples of the tiles around it, the meters of x and z in the world in `uv0` and the place in the textures of its terrain in `uv1`. The triangles of cells with a hole are missing. Throws `std::invalid_argument` for a chunk that the tiles do not hold.
    [[nodiscard]] static graphics3d::MeshData3D buildMesh(std::span<const Tile> tiles, const Chunk& chunk);

    // The corner of a chunk at the smallest x and z and at the height of the position of its terrain, where its mesh starts.
    [[nodiscard]] static math::Vec3 getOrigin(const Terrain3D& terrain, const Chunk& chunk) noexcept;

  private:
    // A chunk of the selection while it forms, by its level and place in the cells of the smallest chunks of its tile.
    struct Leaf {
        std::size_t tile = 0;
        int level = 0;
        int column = 0;
        int row = 0;
    };

    void checkTiles(std::span<const Tile> tiles) const;
    void split(std::span<const Tile> tiles, math::Vec3 viewer, const Options& options);
    void fillLevels(std::span<const Tile> tiles);
    [[nodiscard]] bool balance(std::span<const Tile> tiles);
    [[nodiscard]] int getLevelAt(std::span<const Tile> tiles, std::size_t tile, int column, int row) const noexcept;
    [[nodiscard]] std::uint8_t getStitches(std::span<const Tile> tiles, const Leaf& leaf) const noexcept;
    [[nodiscard]] static math::Box3D getBounds(const Terrain3D& terrain, int level, int column, int row);
    [[nodiscard]] static std::optional<std::size_t> findTile(std::span<const Tile> tiles, int column, int row) noexcept;
    [[nodiscard]] static std::optional<float> getWorldHeight(std::span<const Tile> tiles, std::size_t tile, int column, int row) noexcept;
    [[nodiscard]] static math::Vec3 getSlope(std::span<const Tile> tiles, std::size_t tile, int column, int row) noexcept;

    std::vector<Leaf> leaves;
    std::vector<Leaf> pending;
    std::vector<Leaf> balanced;
    std::vector<std::int8_t> levels;
    std::vector<Chunk> chunks;
};

} // namespace haylen::terrain3d
