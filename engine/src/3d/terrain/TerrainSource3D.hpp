#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>

#include "haylen/3d/terrain/Terrain3D.hpp"
#include "haylen/3d/terrain/TerrainLod3D.hpp"
#include "haylen/3d/terrain/TerrainTiles3D.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/RayHit3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::terrain3d {

// The ground of a terrain component, one terrain or the tiles of a large world, which what the component draws and what it collides with read the same way, as a list of tiles.
class TerrainSource3D final {
  public:
    TerrainSource3D() = default;
    explicit TerrainSource3D(std::shared_ptr<Terrain3D> value) noexcept;
    explicit TerrainSource3D(std::shared_ptr<TerrainTiles3D> value) noexcept;

    [[nodiscard]] bool isEmpty() const noexcept {
        return terrain == nullptr && grid == nullptr;
    }
    [[nodiscard]] const std::shared_ptr<Terrain3D>& getTerrain() const noexcept {
        return terrain;
    }
    [[nodiscard]] const std::shared_ptr<TerrainTiles3D>& getGrid() const noexcept {
        return grid;
    }

    [[nodiscard]] std::span<const TerrainLod3D::Tile> getTiles() const noexcept;
    [[nodiscard]] std::shared_ptr<Terrain3D> share(const TerrainLod3D::Tile& tile) const noexcept;

    // Moves the ground so the sample of the smallest x and z, of the terrain or of the tile at column 0 and row 0, lies at the point.
    void setPosition(math::Vec3 value);

    // The first hit of a ray on the finest samples of the ground.
    [[nodiscard]] std::optional<math::RayHit3D> raycast(const math::Ray3D& ray) const noexcept;

    // The same kind of ground with a copy of every terrain.
    [[nodiscard]] TerrainSource3D clone() const;

    // A number that changes with the tiles, the shape of their ground and the place where they lie.
    [[nodiscard]] std::uint64_t getSignature() const noexcept;

    friend bool operator==(const TerrainSource3D& lhs, const TerrainSource3D& rhs) noexcept {
        return lhs.terrain == rhs.terrain && lhs.grid == rhs.grid;
    }

  private:
    std::shared_ptr<Terrain3D> terrain;
    std::shared_ptr<TerrainTiles3D> grid;
    TerrainLod3D::Tile single{};
};

} // namespace haylen::terrain3d
