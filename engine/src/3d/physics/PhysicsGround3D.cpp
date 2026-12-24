#include "3d/physics/PhysicsGround3D.hpp"

#include <cstdint>
#include <utility>

#include "3d/physics/TreeWorlds3D.hpp"
#include "haylen/3d/physics/CollisionCategories3D.hpp"
#include "haylen/3d/physics/PhysicsQueryFilter3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/RaycastHit3D.hpp"

namespace haylen::physics3d {

PhysicsGround3D::PhysicsGround3D(std::shared_ptr<const TreeWorlds3D> attachments, const CollisionCategories3D& names) noexcept : worlds(std::move(attachments)), categories(names) {}

std::optional<animation3d::Ground3D::Hit> PhysicsGround3D::cast(const nodes3d::NodeTree3D& tree, const math::Ray3D& ray, std::span<const std::string> names) const {
    const std::shared_ptr<PhysicsWorld3D> world = worlds->find(tree);
    if (!world) {
        return std::nullopt;
    }

    PhysicsQueryFilter3D filter;
    if (!names.empty()) {
        filter.mask = 0;
        for (const std::string& name : names) {
            filter.mask |= categories.getBit(name);
        }
    }

    const std::optional<RaycastHit3D> found = world->raycast(ray, filter);
    if (!found) {
        return std::nullopt;
    }

    return Hit{.point = found->hit.point, .normal = found->hit.normal};
}

} // namespace haylen::physics3d
