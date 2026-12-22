#include "3d/physics/ArticulationContacts3D.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "haylen/3d/physics/World.hpp"

namespace haylen::physics3d {

void ArticulationContacts3D::clear(ArticulationSolver3D& solver) {
    contacts.clear();
    supports.clear();
    holds.clear();
    touched.clear();
    gravities.clear();
    solver.clearBodies();
}

math::Vec3 ArticulationContacts3D::tangentOf(math::Vec3 normal) {
    const math::Vec3 across = std::abs(normal.x) < 0.57F ? math::Vec3{1.0F, 0.0F, 0.0F} : math::Vec3{0.0F, 1.0F, 0.0F};
    return math::Vec3::cross(normal, across).getNormalized();
}

double ArticulationContacts3D::frictionOf(const Body& body, const Body& other) {
    const Body::CombineRule rule = std::max(body.getFrictionCombine(), other.getFrictionCombine());
    return static_cast<double>(Body::combine(rule, body.getFriction(), other.getFriction()));
}

// A body that does not collide with static bodies leaves them out of its contacts here too.
void ArticulationContacts3D::collect(World& world, const ArticulationDynamics3D& dynamics, const Body& body, std::size_t joint, std::span<const Body> ignored, const CollisionFilter& filter, ArticulationSolver3D& solver) {
    const Body::Transform transform = dynamics.getTransform(joint);
    const bool meetsStatic = body.isCollidingWithStatic();
    hits.clear();
    world.collideContacts(*body.getShape(), transform, hits, {.mask = filter.mask, .ignore = ignored});
    for (const ShapeHit3D& hit : hits) {
        const Body::Type type = hit.body.getType();
        if (!filter.canCollide(hit.body.getFilter()) || (type == Body::Type::Static && !meetsStatic)) {
            continue;
        }

        const math::Vec3 tangent = tangentOf(hit.normal);
        Contact contact{.joint = joint, .body = hit.body, .point = hit.point, .local = transform.rotation.getInverse().rotate(hit.point - transform.position), .normal = hit.normal, .tangent = tangent, .bitangent = math::Vec3::cross(hit.normal, tangent), .depth = hit.depth, .friction = frictionOf(body, hit.body)};
        if (type == Body::Type::Dynamic) {
            contact.state = stateOf(world, hit.body, solver);
            contact.center = hit.body.getWorldCenter();
        } else if (type == Body::Type::Kinematic) {
            contact.velocity = hit.body.getVelocityAt(hit.point);
        }

        contacts.push_back(contact);
    }
}

void ArticulationContacts3D::collectJoints(World& world, const ArticulationDynamics3D& dynamics, const Body& body, std::span<const Body> links, ArticulationSolver3D& solver) {
    world.getSimulation().readJointRows(body.getId(), jointRows);
    const Body::Transform base = dynamics.getTransform(0);
    const math::Quat inverse = base.rotation.getInverse();
    for (const Simulation::JointRow& row : jointRows) {
        Hold hold{.row = row, .local = inverse.rotate(row.point - base.position), .rotation = base.rotation};
        if (row.other) {
            const Body other{&world, world.getKey(), *row.other};
            const auto found = std::ranges::find(links, other);
            if (found != links.end()) {
                hold.link = static_cast<std::size_t>(found - links.begin()) + 1;
                const Body::Transform transform = dynamics.getTransform(*hold.link);
                hold.linkLocal = transform.rotation.getInverse().rotate(row.otherPoint - transform.position);
                hold.linkRotation = transform.rotation;
            } else if (other.getType() == Body::Type::Dynamic) {
                hold.other = other;
                hold.state = stateOf(world, other, solver);
                hold.center = other.getWorldCenter();
            } else if (other.getType() == Body::Type::Kinematic) {
                hold.velocity = other.getVelocityAt(row.otherPoint);
                hold.spin = other.getAngularVelocity();
            }
        }

        holds.push_back(hold);
    }
}

// The dynamic bodies of the solve leave each other out too, so no pair of them holds the other up twice.
void ArticulationContacts3D::collectSupports(World& world, std::span<const Body> ignored) {
    skipped.assign(ignored.begin(), ignored.end());
    skipped.insert(skipped.end(), touched.begin(), touched.end());
    for (std::size_t state = 0; state < touched.size(); ++state) {
        const Body& body = touched[state];
        const CollisionFilter filter = body.getFilter();
        const bool meetsStatic = body.isCollidingWithStatic();
        hits.clear();
        world.collideContacts(*body.getShape(), body.getTransform(), hits, {.mask = filter.mask, .ignore = skipped});
        for (const ShapeHit3D& hit : hits) {
            const Body::Type type = hit.body.getType();
            if (type == Body::Type::Dynamic || !filter.canCollide(hit.body.getFilter()) || (type == Body::Type::Static && !meetsStatic)) {
                continue;
            }

            const math::Vec3 tangent = tangentOf(hit.normal);
            Support support{.state = state, .center = body.getWorldCenter(), .point = hit.point, .normal = hit.normal, .tangent = tangent, .bitangent = math::Vec3::cross(hit.normal, tangent), .depth = hit.depth, .friction = frictionOf(body, hit.body)};
            if (type == Body::Type::Kinematic) {
                support.velocity = hit.body.getVelocityAt(hit.point);
            }

            supports.push_back(support);
        }
    }
}

std::size_t ArticulationContacts3D::stateOf(const World& world, const Body& body, ArticulationSolver3D& solver) {
    const auto found = std::ranges::find(touched, body);
    if (found != touched.end()) {
        return static_cast<std::size_t>(found - touched.begin());
    }

    touched.push_back(body);
    gravities.push_back(world.getGravity() * body.getGravityScale());
    return solver.addBody({.linear = body.getLinearVelocity(), .angular = body.getAngularVelocity(), .inverseMass = 1.0F / body.getMass(), .inverseInertia = body.getInverseInertia()});
}

// The world adds the gravity of a dynamic body before it solves its contacts and joints, as each substep does here.
void ArticulationContacts3D::addRows(ArticulationSolver3D& solver, const ArticulationDynamics3D& dynamics, float slop, float seconds) {
    for (std::size_t state = 0; state < gravities.size(); ++state) {
        solver.changeBody(state).linear += gravities[state] * seconds;
    }

    addSupportRows(solver, slop, seconds);
    const double step = static_cast<double>(seconds);
    for (Contact& contact : contacts) {
        const Body::Transform transform = dynamics.getTransform(contact.joint);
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

    addHoldRows(solver, dynamics, seconds);
}

ArticulationSolver3D::BodyPart ArticulationContacts3D::partOf(const Support& support, math::Vec3 direction) {
    return {.body = support.state, .direction = -direction, .arm = math::Vec3::cross(support.point - support.center, -direction)};
}

// A row of a support moves no joint of the tree and pushes its body the other way of its part, so it holds the body out of what holds it up as a contact holds a link.
void ArticulationContacts3D::addSupportRows(ArticulationSolver3D& solver, float slop, float seconds) {
    const double step = static_cast<double>(seconds);
    const double infinite = std::numeric_limits<double>::infinity();
    for (Support& support : supports) {
        const double depth = static_cast<double>(support.depth) - support.moved;
        const double excess = depth - static_cast<double>(slop);
        const double target = (excess > 0.0 ? kRecovery : 1.0) * excess / step;
        support.row = solver.addRow({.target = target + static_cast<double>(math::Vec3::dot(support.normal, support.velocity)), .lower = 0.0, .upper = infinite, .body = partOf(support, support.normal)});
        for (const math::Vec3 direction : {support.tangent, support.bitangent}) {
            const double moving = static_cast<double>(math::Vec3::dot(direction, support.velocity));
            solver.addRow({.target = moving, .normal = support.row, .friction = support.friction, .body = partOf(support, direction)});
        }
    }
}

double ArticulationContacts3D::movedAlong(bool turn, math::Vec3 direction, const ArticulationDynamics3D& dynamics, std::size_t joint, math::Vec3 local, const math::Quat& rotation, math::Vec3 start) {
    const Body::Transform transform = dynamics.getTransform(joint);
    if (!turn) {
        const math::Vec3 point = transform.position + transform.rotation.rotate(local);
        return static_cast<double>(math::Vec3::dot(direction, point - start));
    }

    const math::Quat moved = transform.rotation * rotation.getInverse();
    if (math::Vec3{moved.x, moved.y, moved.z}.isZero()) {
        return 0.0;
    }

    return static_cast<double>(math::Vec3::dot(direction, moved.getAxis() * moved.getAngle()));
}

ArticulationDynamics3D::Wrench ArticulationContacts3D::pushOf(bool turn, math::Vec3 direction, const ArticulationDynamics3D& dynamics, std::size_t joint, math::Vec3 local) {
    if (turn) {
        return {.moment = direction, .force = {}};
    }

    const Body::Transform transform = dynamics.getTransform(joint);
    const math::Vec3 point = transform.position + transform.rotation.rotate(local);
    return {.moment = math::Vec3::cross(point - dynamics.getReference(), direction), .force = direction};
}

math::Vec3 ArticulationContacts3D::armOf(const Hold& hold) {
    return hold.row.otherTurn ? hold.row.otherDirection : math::Vec3::cross(hold.row.otherPoint - hold.center, hold.row.otherDirection);
}

double ArticulationContacts3D::otherVelocity(const Hold& hold, const ArticulationSolver3D& solver) {
    const math::Vec3 direction = hold.row.otherDirection;
    if (!hold.state) {
        return static_cast<double>(math::Vec3::dot(direction, hold.row.otherTurn ? hold.spin : hold.velocity));
    }

    const ArticulationSolver3D::BodyState& state = solver.getBody(*hold.state);
    const math::Vec3 linear = hold.row.otherTurn ? math::Vec3{} : state.linear;
    return static_cast<double>(math::Vec3::dot(direction, linear) + math::Vec3::dot(armOf(hold), state.angular));
}

// A row of a hold measures the body against the other side, so a link of the tree on the other side takes the opposite of its push, and a body outside the tree moves back in the solve or adds its own motion to the target. A row with a spring closes its depth through the spring, which the solver turns into its pull, and a rigid one by a share of it.
void ArticulationContacts3D::addHoldRows(ArticulationSolver3D& solver, const ArticulationDynamics3D& dynamics, float seconds) {
    const double step = static_cast<double>(seconds);
    for (Hold& hold : holds) {
        const Simulation::JointRow& row = hold.row;
        double depth = static_cast<double>(row.depth) - movedAlong(row.turn, row.direction, dynamics, 0, hold.local, hold.rotation, row.point) + hold.moved;
        if (hold.link) {
            depth += movedAlong(row.otherTurn, row.otherDirection, dynamics, *hold.link, hold.linkLocal, hold.linkRotation, row.otherPoint);
        }

        const double moving = hold.state ? 0.0 : otherVelocity(hold, solver);
        ArticulationSolver3D::Row filled{.target = static_cast<double>(row.velocity) + moving, .lower = static_cast<double>(row.lower) * step, .upper = static_cast<double>(row.upper) * step};
        if (row.spring) {
            const Joint::Spring& spring = *row.spring;
            const bool frequency = spring.mode == Joint::SpringMode::Frequency;
            filled.spring = ArticulationSolver3D::Spring{.frequency = frequency ? static_cast<double>(spring.frequency) : 0.0, .stiffness = frequency ? 0.0 : static_cast<double>(spring.stiffness), .damping = static_cast<double>(spring.damping), .depth = depth, .seconds = step};
        } else {
            const double rate = depth > 0.0 || row.lower < 0.0F ? kRecovery : 1.0;
            filled.target += rate * depth / step;
        }

        if (hold.state) {
            filled.body = ArticulationSolver3D::BodyPart{.body = *hold.state, .direction = row.otherTurn ? math::Vec3{} : row.otherDirection, .arm = armOf(hold)};
        }

        hold.index = solver.addRow(filled);
        const std::span<double> jacobian = solver.getJacobian(hold.index);
        dynamics.computeRow(0, pushOf(row.turn, row.direction, dynamics, 0, hold.local), jacobian);
        if (!hold.link) {
            continue;
        }

        linkRow.resize(jacobian.size());
        dynamics.computeRow(*hold.link, pushOf(row.otherTurn, row.otherDirection, dynamics, *hold.link, hold.linkLocal), linkRow);
        for (std::size_t degree = 0; degree < jacobian.size(); ++degree) {
            jacobian[degree] -= linkRow[degree];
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
    dynamics.computeRow(contact.joint, push, solver.getJacobian(index));
    return index;
}

void ArticulationContacts3D::gather(const ArticulationSolver3D& solver, float seconds) {
    for (Contact& contact : contacts) {
        const auto normal = static_cast<float>(solver.getImpulse(contact.row));
        const auto along = static_cast<float>(solver.getImpulse(contact.row + 1));
        const auto across = static_cast<float>(solver.getImpulse(contact.row + 2));
        contact.impulse += contact.normal * normal + contact.tangent * along + contact.bitangent * across;
    }

    for (Support& support : supports) {
        const ArticulationSolver3D::BodyState& state = solver.getBody(support.state);
        const math::Vec3 velocity = state.linear + math::Vec3::cross(state.angular, support.point - support.center);
        support.moved += static_cast<double>(math::Vec3::dot(support.normal, velocity - support.velocity) * seconds);
    }

    for (Hold& hold : holds) {
        hold.impulse += solver.getImpulse(hold.index);
        if (!hold.link) {
            hold.moved += otherVelocity(hold, solver) * static_cast<double>(seconds);
        }
    }
}

// The rows of one joint follow each other, so the load of a joint is the sum of its rows on the body that carries the tree, as forces along the moves and torques around the turns.
void ArticulationContacts3D::push(World& world, float deltaSeconds) {
    for (Contact& contact : contacts) {
        if (contact.state && !contact.impulse.isZero()) {
            contact.body.applyImpulse(-contact.impulse, contact.point);
        }
    }

    for (Hold& hold : holds) {
        if (!hold.other || hold.impulse == 0.0) {
            continue;
        }

        const math::Vec3 impulse = hold.row.otherDirection * static_cast<float>(-hold.impulse);
        if (hold.row.otherTurn) {
            hold.other->applyAngularImpulse(impulse);
        } else {
            hold.other->applyImpulse(impulse, hold.row.otherPoint);
        }
    }

    Simulation::Forces load{};
    for (std::size_t index = 0; index < holds.size(); ++index) {
        const Hold& hold = holds[index];
        const math::Vec3 held = hold.row.direction * static_cast<float>(hold.impulse / static_cast<double>(deltaSeconds));
        if (hold.row.turn) {
            load.torque += held;
        } else {
            load.force += held;
        }

        const bool last = index + 1 == holds.size() || holds[index + 1].row.joint != hold.row.joint;
        if (last) {
            world.changeSimulation().markJointSolved(hold.row.joint, load);
            load = {};
        }
    }
}

} // namespace haylen::physics3d
