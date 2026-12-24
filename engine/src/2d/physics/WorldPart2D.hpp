#pragma once

#include <memory>
#include <utility>

#include "haylen/nodes/World.hpp"

namespace haylen::physics2d {

class PhysicsWorld2D;

// The physics world of a world of nodes, which the part destroys as it goes.
class WorldPart2D final : public nodes::World::Part {
  public:
    explicit WorldPart2D(std::shared_ptr<PhysicsWorld2D> held) noexcept : world(std::move(held)) {}
    ~WorldPart2D() override;

    WorldPart2D(const WorldPart2D&) = delete;
    WorldPart2D& operator=(const WorldPart2D&) = delete;

    [[nodiscard]] const std::shared_ptr<PhysicsWorld2D>& getWorld() const noexcept {
        return world;
    }

  private:
    std::shared_ptr<PhysicsWorld2D> world;
};

} // namespace haylen::physics2d
