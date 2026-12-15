#pragma once

#include <memory>
#include <vector>

namespace haylen::nodes3d {
class NodeTree3D;
}

namespace haylen::physics3d {

class World;

// The worlds that trees of 3D nodes are attached to, which the physics components of a tree join, such as its vehicles. A tree has one world at most, and its attachment ends with the tree, with the world or with `detach`.
class TreeWorlds3D final {
  public:
    // Attaches the tree to the world, in place of the world it had.
    void attach(const std::shared_ptr<nodes3d::NodeTree3D>& tree, const std::shared_ptr<World>& world);
    void detach(const nodes3d::NodeTree3D& tree);

    // The world of the tree while it lives and is not destroyed, or null.
    [[nodiscard]] std::shared_ptr<World> find(const nodes3d::NodeTree3D& tree) const;

  private:
    struct Link {
        std::weak_ptr<nodes3d::NodeTree3D> tree;
        std::weak_ptr<World> world;
    };

    std::vector<Link> links;
};

} // namespace haylen::physics3d
