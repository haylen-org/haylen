#pragma once

#include <memory>
#include <optional>
#include <span>
#include <string>

#include "haylen/3d/animation/Ground3D.hpp"

namespace haylen::physics3d {

class CollisionCategories3D;
class TreeWorlds3D;

// The ground of skeleton modifiers from the bodies of the physics world that each tree of 3D nodes is attached to, which the 3D physics plugin provides as `haylen.animation3d.Ground3D`. A tree without a physics world has no ground, and sensors never count as ground.
class PhysicsGround3D final : public animation3d::Ground3D {
  public:
    PhysicsGround3D(std::shared_ptr<const TreeWorlds3D> attachments, const CollisionCategories3D& names) noexcept;

    [[nodiscard]] std::optional<Hit> cast(const nodes3d::NodeTree3D& tree, const math::Ray3D& ray, std::span<const std::string> categories) const override;

  private:
    std::shared_ptr<const TreeWorlds3D> worlds;
    const CollisionCategories3D& categories;
};

} // namespace haylen::physics3d
