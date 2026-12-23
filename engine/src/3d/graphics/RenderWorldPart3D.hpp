#pragma once

#include <memory>

#include "haylen/core/Connection.hpp"
#include "haylen/nodes/World.hpp"

namespace haylen::nodes3d {
class NodeTree3D;
}

namespace haylen::graphics3d {

class RenderWorld3D;

// The render world of a world of nodes, which stands at the origin of its 3D tree and moves with it, and whose instances the tree leaves as its nodes go.
class RenderWorldPart3D final : public nodes::World::Part {
  public:
    RenderWorldPart3D(std::shared_ptr<RenderWorld3D> held, nodes3d::NodeTree3D& tree);
    ~RenderWorldPart3D() override;

    RenderWorldPart3D(const RenderWorldPart3D&) = delete;
    RenderWorldPart3D& operator=(const RenderWorldPart3D&) = delete;

    [[nodiscard]] const std::shared_ptr<RenderWorld3D>& getWorld() const noexcept {
        return world;
    }

  private:
    std::shared_ptr<RenderWorld3D> world;
    core::Connection shifted;
};

} // namespace haylen::graphics3d
