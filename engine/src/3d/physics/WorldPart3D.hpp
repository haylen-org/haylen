#pragma once

#include <memory>
#include <utility>

#include "haylen/nodes/World.hpp"

namespace haylen::physics3d {

class World;

// The physics world of a world of nodes, which the part destroys as it goes.
class WorldPart3D final : public nodes::World::Part {
  public:
    explicit WorldPart3D(std::shared_ptr<World> held) noexcept : world(std::move(held)) {}
    ~WorldPart3D() override;

    WorldPart3D(const WorldPart3D&) = delete;
    WorldPart3D& operator=(const WorldPart3D&) = delete;

    [[nodiscard]] const std::shared_ptr<World>& getWorld() const noexcept {
        return world;
    }

  private:
    std::shared_ptr<World> world;
};

} // namespace haylen::physics3d
