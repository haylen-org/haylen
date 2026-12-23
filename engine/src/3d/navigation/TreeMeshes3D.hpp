#pragma once

#include <memory>
#include <vector>

#include "3d/navigation/WorldMeshes3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::navigation3d {

// The meshes of every world that has some, in which the agents and the obstacles of a tree of 3D nodes find those of their world.
class TreeMeshes3D final {
  public:
    void add(const std::shared_ptr<WorldMeshes3D>& meshes);

    // The meshes of the world of the tree, or null for a world that has none.
    [[nodiscard]] std::shared_ptr<const WorldMeshes3D> find(const nodes3d::NodeTree3D& tree) const;

    // How far from its own points a mesh or a crowd lies in the tree of the world that holds it, which is zero without a world.
    [[nodiscard]] math::Vec3 getOffset(const NavMesh3D& mesh) const;
    [[nodiscard]] math::Vec3 getOffset(const Crowd3D& crowd) const;

    // Steps the crowds of every world that runs.
    void step(const core::FrameClock& clock, float deltaSeconds, core::JobSystem& jobs);
    [[nodiscard]] bool isMoving(const core::FrameClock& clock) const;

  private:
    std::vector<std::weak_ptr<WorldMeshes3D>> worlds;
};

} // namespace haylen::navigation3d
