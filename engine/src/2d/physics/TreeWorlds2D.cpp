#include "2d/physics/TreeWorlds2D.hpp"

#include <algorithm>
#include <memory>

#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/2d/physics/World2D.hpp"

namespace haylen::physics2d {

// An attachment whose tree or world ended goes as the next one comes, so the links stay as few as the trees that live.
void TreeWorlds2D::attach(const std::shared_ptr<nodes2d::NodeTree2D>& tree, const std::shared_ptr<World2D>& world) {
    std::erase_if(links, [&tree](const Link& link) { return link.tree.expired() || link.world.expired() || link.tree.lock() == tree; });
    links.push_back({.tree = tree, .world = world});
}

void TreeWorlds2D::detach(const nodes2d::NodeTree2D& tree) {
    std::erase_if(links, [&tree](const Link& link) { return link.tree.lock().get() == &tree; });
}

std::shared_ptr<World2D> TreeWorlds2D::find(const nodes2d::NodeTree2D& tree) const {
    for (const Link& link : links) {
        if (link.tree.lock().get() != &tree) {
            continue;
        }

        std::shared_ptr<World2D> world = link.world.lock();
        return world && !world->isDestroyed() ? world : nullptr;
    }

    return nullptr;
}

} // namespace haylen::physics2d
