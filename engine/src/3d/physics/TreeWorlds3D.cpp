#include "3d/physics/TreeWorlds3D.hpp"

#include <algorithm>
#include <memory>

#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"

namespace haylen::physics3d {

// An attachment whose tree or world ended goes as the next one comes, so the links stay as few as the trees that live.
void TreeWorlds3D::attach(const std::shared_ptr<nodes3d::NodeTree3D>& tree, const std::shared_ptr<PhysicsWorld3D>& world) {
    std::erase_if(links, [&tree](const Link& link) { return link.tree.expired() || link.world.expired() || link.tree.lock() == tree; });
    links.push_back({.tree = tree, .world = world});
}

std::shared_ptr<PhysicsWorld3D> TreeWorlds3D::find(const nodes3d::NodeTree3D& tree) const {
    for (const Link& link : links) {
        if (link.tree.lock().get() != &tree) {
            continue;
        }

        std::shared_ptr<PhysicsWorld3D> world = link.world.lock();
        return world && !world->isDestroyed() ? world : nullptr;
    }

    return nullptr;
}

std::shared_ptr<nodes3d::NodeTree3D> TreeWorlds3D::findTree(const PhysicsWorld3D& world) const {
    for (const Link& link : links) {
        if (link.world.lock().get() == &world) {
            return link.tree.lock();
        }
    }

    return nullptr;
}

} // namespace haylen::physics3d
