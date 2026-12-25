#pragma once

#include <memory>
#include <vector>

#include "2d/navigation/WorldMeshes2D.hpp"

namespace haylen::navigation2d {

// The meshes of every world that has some, in which the agents and the obstacles of a tree of 2D nodes find those of their world.
class TreeMeshes2D final {
  public:
    void add(const std::shared_ptr<WorldMeshes2D>& meshes);

    // The meshes of the world of the tree, or null for a world that has none.
    [[nodiscard]] std::shared_ptr<const WorldMeshes2D> find(const nodes2d::NodeTree2D& tree) const;

    // Steps the crowds of every world that runs.
    void step(const core::FrameClock& clock, float deltaSeconds, core::JobSystem& jobs);
    [[nodiscard]] bool isMoving(const core::FrameClock& clock) const;

  private:
    std::vector<std::weak_ptr<WorldMeshes2D>> worlds;
};

} // namespace haylen::navigation2d
