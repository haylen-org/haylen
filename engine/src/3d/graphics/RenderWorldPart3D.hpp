#pragma once

#include <memory>
#include <utility>

#include "haylen/nodes/World.hpp"

namespace haylen::graphics3d {

class RenderWorld3D;

// The render world of a world of nodes, whose instances the tree of the world leaves as its nodes go.
class RenderWorldPart3D final : public nodes::World::Part {
  public:
    explicit RenderWorldPart3D(std::shared_ptr<RenderWorld3D> held) noexcept : world(std::move(held)) {}

    [[nodiscard]] const std::shared_ptr<RenderWorld3D>& getWorld() const noexcept {
        return world;
    }

  private:
    std::shared_ptr<RenderWorld3D> world;
};

} // namespace haylen::graphics3d
