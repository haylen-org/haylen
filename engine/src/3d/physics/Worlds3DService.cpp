#include "3d/physics/Worlds3DService.hpp"

#include <vector>

#include "3d/physics/Shapes3DService.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/PhysicsQueryFilter3D.hpp"
#include "haylen/3d/physics/ShapeHit3D.hpp"
#include "haylen/3d/physics/Worlds3DClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/NodeKeys.hpp"
#include "haylen/nodes/World.hpp"
#include "physics/WorldCalls.hpp"

namespace haylen::physics3d {

Worlds3DService::Worlds3DService(Physics3DPlugin& owner, Shapes3DService& makers) noexcept : plugin(owner), shapes(makers) {}

void Worlds3DService::collideShape(HaylenHandle world, HaylenHandle shape, const BodyTransform3D& transform, const Simulation3DClient::QueryFilter& filter, HaylenSink hits) {
    const std::shared_ptr<physics3d::PhysicsWorld3D> asked = require(world);
    const std::shared_ptr<const CollisionShape3D> standing = requireShape(shape);
    std::vector<ShapeHit3D> found;
    physics::WorldCalls::run([&] { asked->collideShape(*standing, ContractTypes3D::fromContract(transform), found, resolve(*asked, filter)); });
    for (const ShapeHit3D& hit : found) {
        ContractTypes3D::write(hits, Worlds3DClient::ShapeHit{.body = hit.body.getId(), .hasShape = hit.shape.has_value(), .shape = hit.shape.value_or(0), .point = hit.point, .normal = hit.normal, .depth = hit.depth});
    }
}

void Worlds3DService::querySphere(HaylenHandle world, math::Vec3 center, float radius, const Simulation3DClient::QueryFilter& filter, HaylenSink bodies) {
    query(world, filter, bodies, [center, radius](physics3d::PhysicsWorld3D& asked, std::vector<physics3d::Body3D>& found, const PhysicsQueryFilter3D& resolved) { asked.querySphere({.center = center, .radius = radius}, found, resolved); });
}

void Worlds3DService::queryBox(HaylenHandle world, math::Box3D box, const Simulation3DClient::QueryFilter& filter, HaylenSink bodies) {
    query(world, filter, bodies, [&box](physics3d::PhysicsWorld3D& asked, std::vector<physics3d::Body3D>& found, const PhysicsQueryFilter3D& resolved) { asked.queryBox(box, found, resolved); });
}

std::shared_ptr<physics3d::PhysicsWorld3D> Worlds3DService::getWorldOfTree(std::uint64_t tree) {
    return plugin.getWorld(*nodes::NodeKeys::requireWorld(getEngine(), tree, nodes::Dimension::ThreeD));
}

std::shared_ptr<const CollisionShape3D> Worlds3DService::requireShape(HaylenHandle shape) const {
    return shapes.require(shape);
}

} // namespace haylen::physics3d
