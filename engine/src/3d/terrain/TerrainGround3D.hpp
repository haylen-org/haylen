#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "3d/terrain/TerrainSource3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {
class Physics3DPlugin;
class PhysicsWorld3D;
} // namespace haylen::physics3d

namespace haylen::terrain3d {

// The colliders of a terrain component: a static body with a heightfield for each tile of its ground, in the physics world of its tree. The first bodies build at once, so what stands on the ground never falls through it, while the tiles that stream in later and the ground that an edit changes build on the task pool.
class TerrainGround3D final {
  public:
    explicit TerrainGround3D(const physics3d::Physics3DPlugin& plugin) noexcept : physics(plugin) {}
    ~TerrainGround3D();
    TerrainGround3D(const TerrainGround3D&) = delete;
    TerrainGround3D& operator=(const TerrainGround3D&) = delete;

    void setMaterial(float friction, float restitution);

    // Follows the physics world of the tree, or none, and the tiles of the ground with their shape and their place. Bodies that are not enabled collide with nothing.
    void update(const std::shared_ptr<physics3d::PhysicsWorld3D>& world, const TerrainSource3D& source, bool enabled);
    void clear() noexcept;

    // Whether a shape builds, whose body takes it in a later frame.
    [[nodiscard]] bool isBuilding() const noexcept;

    // The bodies that live, one for each tile whose shape is built.
    [[nodiscard]] std::vector<physics3d::Body3D> getBodies() const;

  private:
    // The body of a tile, with the place that it stands at, the revision of the ground that its shape holds, the one of the shape that builds or waits in `built` and whether one builds.
    struct Slab {
        std::shared_ptr<Terrain3D> terrain{};
        physics3d::Body3D body{};
        math::Vec3 position{};
        std::uint32_t held = 0;
        std::uint32_t revision = 0;
        bool building = false;
        std::shared_ptr<const physics3d::CollisionShape3D> built{};
    };

    [[nodiscard]] static physics3d::CollisionShape3D::Settings makeSettings(const Terrain3D& terrain);
    void place(Slab& slab, bool enabled);

    // The box in the space of the body around the chunks of the ground that changed since the shape that the body holds, or none where the whole ground is new.
    [[nodiscard]] static std::optional<math::Box3D> findChange(const Slab& slab);
    void build(const std::shared_ptr<Slab>& slab) const;

    const physics3d::Physics3DPlugin& physics;
    std::shared_ptr<physics3d::PhysicsWorld3D> attached;
    std::vector<std::shared_ptr<Slab>> slabs;
    float friction = physics3d::Body3D::kDefaultFriction;
    float restitution = 0.0F;
};

} // namespace haylen::terrain3d
