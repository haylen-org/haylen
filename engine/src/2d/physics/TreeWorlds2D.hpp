#pragma once

#include <memory>
#include <vector>

namespace haylen::nodes2d {
class NodeTree2D;
}

namespace haylen::physics2d {

class World2D;

// The worlds that trees of 2D nodes are attached to, which the physics components of a tree join, such as its bodies. A tree has one world at most, and its attachment ends with the tree, with the world or with `detach`.
class TreeWorlds2D final {
  public:
    // Attaches the tree to the world, in place of the world it had.
    void attach(const std::shared_ptr<nodes2d::NodeTree2D>& tree, const std::shared_ptr<World2D>& world);
    void detach(const nodes2d::NodeTree2D& tree);

    // The world of the tree while it lives and is not destroyed, or null.
    [[nodiscard]] std::shared_ptr<World2D> find(const nodes2d::NodeTree2D& tree) const;

  private:
    struct Link {
        std::weak_ptr<nodes2d::NodeTree2D> tree;
        std::weak_ptr<World2D> world;
    };

    std::vector<Link> links;
};

} // namespace haylen::physics2d
