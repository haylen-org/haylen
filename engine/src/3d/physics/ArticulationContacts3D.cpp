#include "3d/physics/ArticulationContacts3D.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "haylen/3d/physics/World.hpp"

namespace haylen::physics3d {

void ArticulationContacts3D::collect(World& world, const ArticulationDynamics3D& dynamics, std::span<const Body> links, std::size_t first, std::span<const Body> ignored, const CollisionFilter& filter, ArticulationSolver3D& solver) {
    contacts.clear();
    touched.clear();
    solver.clearBodies();
    for (std::size_t index = 0; index < links.size(); ++index) {
        const Body& body = links[index];
        const std::size_t link = first + index;
        const Body::Transform transform = dynamics.getTransform(link);
        hits.clear();
        world.collideContacts(*body.getShape(), transform, hits, {.mask = filter.mask, .ignore = ignored});
        for (const ShapeHit3D& hit : hits) {
            if (!filter.canCollide(hit.body.getFilter())) {
                continue;
            }

            // The tangents cross the normal with an axis of the world that stands well clear of it, so the same normal always gives the same tangents.
            const math::Vec3 across = std::abs(hit.normal.x) < 0.57F ? math::Vec3{1.0F, 0.0F, 0.0F} : math::Vec3{0.0F, 1.0F, 0.0F};
            const math::Vec3 tangent = math::Vec3::cross(hit.normal, across).getNormalized();
            const Body::CombineRule rule = std::max(body.getFrictionCombine(), hit.body.getFrictionCombine());
            Contact contact{.link = link, .body = hit.body, .point = hit.point, .local = transform.rotation.getInverse().rotate(hit.point - transform.position), .normal = hit.normal, .tangent = tangent, .bitangent = math::Vec3::cross(hit.normal, tangent), .depth = hit.depth, .friction = static_cast<double>(Body::combine(rule, body.getFriction(), hit.body.getFriction()))};
            const Body::Type type = hit.body.getType();
            if (type == Body::Type::Dynamic) {
                contact.state = stateOf(hit.body, solver);
                contact.center = hit.body.getWorldCenter();
            } else if (type == Body::Type::Kinematic) {
                contact.velocity = hit.body.getVelocityAt(hit.point);
            }

            contacts.push_back(contact);
        }
    }
}

std::size_t ArticulationContacts3D::stateOf(const Body& body, ArticulationSolver3D& solver) {
    const auto found = std::ranges::find(touched, body);
    if (found != touched.end()) {
        return static_cast<std::size_t>(found - touched.begin());
    }

    touched.push_back(body);
    return solver.addBody({.linear = body.getLinearVelocity(), .angular = body.getAngularVelocity(), .inverseMass = 1.0F / body.getMass(), .inverseInertia = body.getInverseInertia()});
}

void ArticulationContacts3D::addRows(ArticulationSolver3D& solver, const ArticulationDynamics3D& dynamics, float slop, float seconds) {
    const double step = static_cast<double>(seconds);
    for (Contact& contact : contacts) {
        const Body::Transform transform = dynamics.getTransform(contact.link);
        const math::Vec3 point = transform.position + transform.rotation.rotate(contact.local);
        const double depth = static_cast<double>(contact.depth - math::Vec3::dot(contact.normal, point - contact.point));
        const double excess = depth - static_cast<double>(slop);
        const double target = (excess > 0.0 ? kRecovery : 1.0) * excess / step;
        const double infinite = std::numeric_limits<double>::infinity();
        contact.row = addRow(solver, dynamics, contact, point, contact.normal, {.target = target + static_cast<double>(math::Vec3::dot(contact.normal, contact.velocity)), .lower = 0.0, .upper = infinite});
        for (const math::Vec3 direction : {contact.tangent, contact.bitangent}) {
            const double moving = static_cast<double>(math::Vec3::dot(direction, contact.velocity));
            addRow(solver, dynamics, contact, point, direction, {.target = moving, .normal = contact.row, .friction = contact.friction});
        }
    }
}

std::size_t ArticulationContacts3D::addRow(ArticulationSolver3D& solver, const ArticulationDynamics3D& dynamics, const Contact& contact, math::Vec3 point, math::Vec3 direction, const ArticulationSolver3D::Row& row) const {
    ArticulationSolver3D::Row filled = row;
    if (contact.state) {
        filled.body = ArticulationSolver3D::BodyPart{.body = *contact.state, .direction = direction, .arm = math::Vec3::cross(contact.point - contact.center, direction)};
    }

    const std::size_t index = solver.addRow(filled);
    const ArticulationDynamics3D::Wrench push{.moment = math::Vec3::cross(point - dynamics.getReference(), direction), .force = direction};
    dynamics.computeRow(contact.link, push, solver.getJacobian(index));
    return index;
}

void ArticulationContacts3D::gather(const ArticulationSolver3D& solver) {
    for (Contact& contact : contacts) {
        const auto normal = static_cast<float>(solver.getImpulse(contact.row));
        const auto along = static_cast<float>(solver.getImpulse(contact.row + 1));
        const auto across = static_cast<float>(solver.getImpulse(contact.row + 2));
        contact.impulse += contact.normal * normal + contact.tangent * along + contact.bitangent * across;
    }
}

void ArticulationContacts3D::push() {
    for (Contact& contact : contacts) {
        if (contact.state && !contact.impulse.isZero()) {
            contact.body.applyImpulse(-contact.impulse, contact.point);
        }
    }
}

} // namespace haylen::physics3d
