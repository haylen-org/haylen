#pragma once

#include <memory>
#include <vector>

namespace haylen::nodes2d {
class NodeTree2D;
}

namespace haylen::physics2d {

class PhysicsWorld2D;

// The worlds that trees of 2D nodes are attached to, which the physics components of a tree join, such as its bodies. A tree has one world at most, the physics world of its `nodes::World`, and its attachment ends with the tree or with the world.
class TreeWorlds2D final {
  public:
    // Attaches the tree to the world, in place of the world it had.
    void attach(const std::shared_ptr<nodes2d::NodeTree2D>& tree, const std::shared_ptr<PhysicsWorld2D>& world);

    // The world of the tree while it lives and is not destroyed, or null.
    [[nodiscard]] std::shared_ptr<PhysicsWorld2D> find(const nodes2d::NodeTree2D& tree) const;

    // The tree that is attached to the world, or null.
    [[nodiscard]] std::shared_ptr<nodes2d::NodeTree2D> findTree(const PhysicsWorld2D& world) const;

  private:
    struct Link {
        std::weak_ptr<nodes2d::NodeTree2D> tree;
        std::weak_ptr<PhysicsWorld2D> world;
    };

    std::vector<Link> links;
};

} // namespace haylen::physics2d
