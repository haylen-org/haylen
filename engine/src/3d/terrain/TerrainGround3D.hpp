#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "3d/terrain/TerrainSource3D.hpp"
#include "haylen/3d/physics/Body.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {
class Physics3DPlugin;
class World;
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
    void update(const std::shared_ptr<physics3d::World>& world, const TerrainSource3D& source, bool enabled);
    void clear() noexcept;

    // Whether a shape builds, whose body takes it in a later frame.
    [[nodiscard]] bool isBuilding() const noexcept;

    // The bodies that live, one for each tile whose shape is built.
    [[nodiscard]] std::vector<physics3d::Body> getBodies() const;

  private:
    // The body of a tile, with the place that it stands at, the revision of the ground that its shape holds, the one of the shape that builds or waits in `built` and whether one builds.
    struct Slab {
        std::shared_ptr<Terrain3D> terrain{};
        physics3d::Body body{};
        math::Vec3 position{};
        std::uint32_t held = 0;
        std::uint32_t revision = 0;
        bool building = false;
        std::shared_ptr<const physics3d::CollisionShape3D> built{};
    };

    // The coarsest levels of a terrain, whose finest one splits the ground into the 16 squares at most that the bodies wake in.
    static constexpr int kWakeLevels = 3;

    [[nodiscard]] static physics3d::CollisionShape3D::Settings makeSettings(const Terrain3D& terrain);
    void place(Slab& slab, bool enabled);

    // Wakes the bodies over the chunks of the ground that changed since the shape that the body holds, which would otherwise hang where the ground was.
    void wake(const Slab& slab) const;

    // The box in the world around the chunks that changed inside one chunk of a level.
    [[nodiscard]] static math::Box3D findChange(const Slab& slab, int level, int column, int row);
    void build(const std::shared_ptr<Slab>& slab) const;

    const physics3d::Physics3DPlugin& physics;
    std::shared_ptr<physics3d::World> attached;
    std::vector<std::shared_ptr<Slab>> slabs;
    float friction = 0.2F;
    float restitution = 0.0F;
};

} // namespace haylen::terrain3d
