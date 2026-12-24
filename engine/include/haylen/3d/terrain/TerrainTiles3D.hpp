#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "haylen/3d/terrain/Terrain3D.hpp"
#include "haylen/3d/terrain/TerrainLod3D.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/RayHit3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::terrain3d {

// A large world of terrain tiles on a grid, which streams the tiles around a viewer. Each tile is a terrain with the options of `tile`, placed `size` meters from its neighbors, and the tile at column 0 and row 0 lies at the position of those options. The streaming says which tiles to load, nearest first, and which it let go, and the app reads each tile wherever it keeps it, such as a file that it reads asynchronously, and places it. A tile takes the heights of the edges and corners that it shares with the tiles already placed, so the tiles always meet.
class TerrainTiles3D final {
  public:
    // A tile loads once its square lies within `loadRadius` meters of the viewer on x and z and goes once it lies past `unloadRadius`.
    struct Options {
        Terrain3D::Options tile{};
        float loadRadius = 512.0F;
        float unloadRadius = 768.0F;
    };

    struct Key {
        int column = 0;
        int row = 0;

        friend bool operator==(const Key&, const Key&) = default;
    };

    // The tiles to load, which the streaming waits for, and the tiles that it let go, both placed and waited for.
    struct Changes {
        std::vector<Key> wanted{};
        std::vector<Key> released{};
    };

    static constexpr std::size_t kMaxTiles = 4096;

    // The farthest column and row from the tile at column 0 and row 0 that a viewer reaches, up to which a float tells every tile from the next.
    static constexpr int kMaxPlace = 1 << 24;

    // Throws `std::invalid_argument` for tile options that a terrain refuses, radii that are not finite or an unload radius below the load radius, or radii that reach more than `kMaxTiles` tiles.
    explicit TerrainTiles3D(const Options& value);

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // Tiles of their own with the same options and a copy of every placed terrain, whose streaming waits for nothing yet.
    [[nodiscard]] std::shared_ptr<TerrainTiles3D> clone() const;

    // Moves the grid with its placed tiles so the tile at column 0 and row 0 lies at the point, such as with the origin of a large world. Throws `std::invalid_argument` for a point that is not finite.
    void setPosition(math::Vec3 value);

    // Brings the tiles up to date with the viewer and returns what changed, which the next update replaces. Throws `std::invalid_argument` for a viewer that is not finite or lies farther than `kMaxPlace` tiles from the position of the tiles.
    const Changes& update(math::Vec3 viewer);

    // The options of the terrain of a tile, with the position of its place now, which a tile that the streaming waits for keeps, so `place` takes the terrain that they make wherever the grid moved since.
    [[nodiscard]] Terrain3D::Options makeTileOptions(Key key) noexcept;

    [[nodiscard]] bool isWanted(Key key) const noexcept;

    // Places the terrain of a tile that the streaming waits for, which the tiles then share with the app and move to its place in the grid, and returns it. Throws `std::invalid_argument` for a tile that it does not wait for, such as one it let go while it loaded, or a missing terrain or one whose options are not those that `makeTileOptions` made last for the tile.
    Terrain3D& place(Key key, std::shared_ptr<Terrain3D> terrain);

    [[nodiscard]] Terrain3D* find(Key key) noexcept;
    [[nodiscard]] const Terrain3D* find(Key key) const noexcept;

    // The terrain of a placed tile as the tiles share it, or nothing.
    [[nodiscard]] std::shared_ptr<Terrain3D> share(Key key) const noexcept;

    // The tiles that are placed, for the level of detail.
    [[nodiscard]] std::span<const TerrainLod3D::Tile> getTiles() const noexcept {
        return tiles;
    }

    // The height and normal of the surface of the placed tiles at a point of x and z, and the first hit of a ray on them.
    [[nodiscard]] std::optional<float> getHeight(float x, float z) const noexcept;
    [[nodiscard]] std::optional<math::Vec3> getNormal(float x, float z) const noexcept;
    [[nodiscard]] std::optional<math::RayHit3D> raycast(const math::Ray3D& ray) const noexcept;

  private:
    struct Slot {
        Key key{};
        std::shared_ptr<Terrain3D> terrain{};
    };

    // A tile that the streaming waits for and the place that its terrain was made for, which the grid may leave while the terrain loads.
    struct Waiting {
        Key key{};
        math::Vec3 place{};
    };

    [[nodiscard]] std::optional<std::size_t> findSlot(Key key) const noexcept;
    [[nodiscard]] float getDistance(Key key, math::Vec3 viewer) const noexcept;
    [[nodiscard]] math::Vec3 getPlace(Key key) const noexcept;
    [[nodiscard]] const Terrain3D* findAt(float x, float z) const noexcept;
    void shareEdges(Key key, Terrain3D& terrain) const;
    void refreshTiles();

    Options options;
    std::vector<Slot> slots;
    std::vector<Waiting> waiting;
    std::vector<TerrainLod3D::Tile> tiles;
    Changes changes;
};

} // namespace haylen::terrain3d
