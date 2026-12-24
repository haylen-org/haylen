#pragma once

#include <memory>
#include <vector>

namespace haylen::nodes3d {
class NodeTree3D;
}

namespace haylen::physics3d {

class PhysicsWorld3D;

// The worlds that trees of 3D nodes are attached to, which the physics components of a tree join, such as its vehicles. A tree has one world at most, the physics world of its `nodes::World`, and its attachment ends with the tree or with the world.
class TreeWorlds3D final {
  public:
    // Attaches the tree to the world, in place of the world it had.
    void attach(const std::shared_ptr<nodes3d::NodeTree3D>& tree, const std::shared_ptr<PhysicsWorld3D>& world);

    // The world of the tree while it lives and is not destroyed, or null.
    [[nodiscard]] std::shared_ptr<PhysicsWorld3D> find(const nodes3d::NodeTree3D& tree) const;

    // The tree that is attached to the world, or null.
    [[nodiscard]] std::shared_ptr<nodes3d::NodeTree3D> findTree(const PhysicsWorld3D& world) const;

  private:
    struct Link {
        std::weak_ptr<nodes3d::NodeTree3D> tree;
        std::weak_ptr<PhysicsWorld3D> world;
    };

    std::vector<Link> links;
};

} // namespace haylen::physics3d
