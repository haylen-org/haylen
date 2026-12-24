#pragma once

#include <memory>

#include "haylen/core/Connection.hpp"
#include "haylen/nodes/World.hpp"

namespace haylen::nodes3d {
class NodeTree3D;
}

namespace haylen::physics3d {

class PhysicsWorld3D;

// The physics world that a world of nodes keeps, which stands at the origin of its 3D tree, moves with it and ends with the world.
class WorldPart3D final : public nodes::World::Part {
  public:
    WorldPart3D(std::shared_ptr<PhysicsWorld3D> held, nodes3d::NodeTree3D& tree);
    ~WorldPart3D() override;

    WorldPart3D(const WorldPart3D&) = delete;
    WorldPart3D& operator=(const WorldPart3D&) = delete;

    [[nodiscard]] const std::shared_ptr<PhysicsWorld3D>& getWorld() const noexcept {
        return world;
    }

  private:
    std::shared_ptr<PhysicsWorld3D> world;
    core::Connection shifting;
    core::Connection shifted;
};

} // namespace haylen::physics3d
