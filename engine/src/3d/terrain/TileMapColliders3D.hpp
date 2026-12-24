#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/terrain/TileMap3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {
class PhysicsWorld3D;
} // namespace haylen::physics3d

namespace haylen::terrain3d {

// The colliders of a tile map in the physics world of its tree: for each chunk one static body for each pair of a friction and a restitution that its tiles have, whose shape joins the shapes of those tiles. A change of a cell gives the bodies of its chunk another shape at once and wakes what rests there, so what a person builds holds from the next step on.
class TileMapColliders3D final {
  public:
    TileMapColliders3D() = default;
    ~TileMapColliders3D();
    TileMapColliders3D(const TileMapColliders3D&) = delete;
    TileMapColliders3D& operator=(const TileMapColliders3D&) = delete;

    // Follows the physics world of the tree, or none, and the map, or none. Bodies that are not enabled collide with nothing. Throws `std::invalid_argument` with a sentence that names the tile whose shape the physics refuses.
    void update(const std::shared_ptr<physics3d::PhysicsWorld3D>& world, const std::shared_ptr<const TileMap3D>& value, bool enabled);
    void clear() noexcept;

    [[nodiscard]] std::vector<physics3d::Body3D> getBodies() const;

  private:
    // A friction and a restitution, by which the tiles of a chunk share a body.
    using Material = std::pair<float, float>;

    // The shape of a tile, with its center in the space of the tile, or no shape for a tile that collides with nothing.
    struct TileShape {
        std::shared_ptr<const physics3d::CollisionShape3D> shape{};
        math::Vec3 center{};
    };
    struct Block {
        std::map<Material, physics3d::Body3D> bodies{};
        std::uint64_t revision = 0;
    };

    // Where the bodies stand and the scale of their shapes, from the transform of the map, or nothing for one that flattens the map. A scale that differs by the rounding of a turn alone counts as the same.
    struct Placement {
        math::Vec3 position{};
        math::Quat rotation = math::Quat::identity();
        math::Vec3 scale{1.0F, 1.0F, 1.0F};

        [[nodiscard]] bool operator==(const Placement&) const noexcept = default;
    };

    static constexpr float kScaleTolerance = 1e-4F;

    [[nodiscard]] std::optional<Placement> findPlacement() const;
    [[nodiscard]] const TileShape& getShape(std::int32_t number);

    // Moves the bodies with the map, and forgets their shapes once it takes another scale.
    void follow(const Placement& value);
    void build(const TileMap3D::ChunkPlace& place, Block& block, bool enabled);
    void destroy(Block& block) const noexcept;
    [[nodiscard]] physics3d::Body3D::Transform getTransform(const TileMap3D::ChunkPlace& place) const;

    std::shared_ptr<physics3d::PhysicsWorld3D> attached;
    std::shared_ptr<const TileMap3D> map;
    std::map<TileMap3D::ChunkPlace, Block> blocks;
    std::map<std::int32_t, TileShape> shapes;
    std::optional<Placement> placement;
    std::uint64_t heldCells = 0;
    std::shared_ptr<const Tileset3D> heldTileset;
    std::uint64_t heldTiles = 0;
};

} // namespace haylen::terrain3d
