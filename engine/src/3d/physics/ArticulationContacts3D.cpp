#include "3d/physics/ArticulationContacts3D.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "haylen/3d/physics/PhysicsWorld3D.hpp"

namespace haylen::physics3d {

void ArticulationContacts3D::clear(ArticulationSolver3D& solver) {
    trees.clear();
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

double ArticulationContacts3D::frictionOf(const Body3D& body, const Body3D& other) {
    const Body3D::CombineRule rule = std::max(body.getFrictionCombine(), other.getFrictionCombine());
    return static_cast<double>(Body3D::combine(rule, body.getFriction(), other.getFriction()));
}

std::optional<ArticulationContacts3D::Node> ArticulationContacts3D::findOther(std::size_t tree, const Body3D& body) const {
    for (std::size_t index = 0; index < trees.size(); ++index) {
        const Tree& other = trees[index];
        if (index == tree) {
            continue;
        }

        if (other.base == body) {
            return Node{.tree = index, .joint = 0};
        }

        const auto found = std::ranges::find(other.links, body);
        if (found != other.links.end()) {
            return Node{.tree = index, .joint = other.firstJoint + static_cast<std::size_t>(found - other.links.begin())};
        }
    }

    return std::nullopt;
}

math::Vec3 ArticulationContacts3D::pointOf(const Node& node, math::Vec3 local) const {
    const Body3D::Transform transform = trees[node.tree].dynamics->getTransform(node.joint);
    return transform.position + transform.rotation.rotate(local);
}

void ArticulationContacts3D::collect(PhysicsWorld3D& world, std::size_t tree, const Body3D& body, std::size_t joint, std::span<const Body3D> ignored, const CollisionFilter3D& filter, ArticulationSolver3D& solver) {
    const Body3D::Transform transform = trees[tree].dynamics->getTransform(joint);
    hits.clear();
    world.collideContacts(*body.getShape(), transform, hits, {.mask = filter.mask, .ignore = ignored});
    for (const ShapeHit3D& hit : hits) {
        if (!filter.canCollide(hit.body.getFilter())) {
            continue;
        }

        const Body3D::Type type = hit.body.getType();
        const std::optional<Node> other = type == Body3D::Type::Static ? std::nullopt : findOther(tree, hit.body);
        if (other && other->tree < tree) {
            continue;
        }

        const math::Vec3 tangent = tangentOf(hit.normal);
        Contact contact{.link = {.tree = tree, .joint = joint}, .body = hit.body, .point = hit.point, .local = transform.rotation.getInverse().rotate(hit.point - transform.position), .normal = hit.normal, .tangent = tangent, .bitangent = math::Vec3::cross(hit.normal, tangent), .depth = hit.depth, .friction = frictionOf(body, hit.body), .other = other};
        if (other) {
            const Body3D::Transform moved = trees[other->tree].dynamics->getTransform(other->joint);
            contact.otherLocal = moved.rotation.getInverse().rotate(hit.point - moved.position);
        } else if (type == Body3D::Type::Dynamic) {
            contact.state = stateOf(world, hit.body, solver);
            contact.center = hit.body.getWorldCenter();
        } else if (type == Body3D::Type::Kinematic) {
            contact.velocity = hit.body.getVelocityAt(hit.point);
        }

        contacts.push_back(contact);
    }
}

void ArticulationContacts3D::collectJoints(PhysicsWorld3D& world, std::size_t tree, ArticulationSolver3D& solver) {
    const ArticulationDynamics3D& dynamics = *trees[tree].dynamics;
    const std::span<const Body3D> links = trees[tree].links;
    world.getSimulation().readJointRows(trees[tree].base->getId(), jointRows);
    const Body3D::Transform base = dynamics.getTransform(0);
    const math::Quat inverse = base.rotation.getInverse();
    for (const Simulation3D::JointRow& row : jointRows) {
        Hold hold{.tree = tree, .row = row, .local = inverse.rotate(row.point - base.position), .rotation = base.rotation};
        if (row.other) {
            const Body3D other{&world, world.getKey(), *row.other};
            const auto found = std::ranges::find(links, other);
            if (found != links.end()) {
                hold.link = trees[tree].firstJoint + static_cast<std::size_t>(found - links.begin());
                const Body3D::Transform transform = dynamics.getTransform(*hold.link);
                hold.linkLocal = transform.rotation.getInverse().rotate(row.otherPoint - transform.position);
                hold.linkRotation = transform.rotation;
            } else if (other.getType() == Body3D::Type::Dynamic) {
                hold.other = other;
                hold.state = stateOf(world, other, solver);
                hold.center = other.getWorldCenter();
            } else if (other.getType() == Body3D::Type::Kinematic) {
                hold.velocity = other.getVelocityAt(row.otherPoint);
                hold.spin = other.getAngularVelocity();
            }
        }

        holds.push_back(hold);
    }
}

// The dynamic bodies of the solve leave each other out too, so no pair of them holds the other up twice, and the rows of the links hold what they touch.
void ArticulationContacts3D::collectSupports(PhysicsWorld3D& world) {
    skipped.assign(touched.begin(), touched.end());
    for (const Tree& tree : trees) {
        skipped.insert(skipped.end(), tree.links.begin(), tree.links.end());
    }

    for (std::size_t state = 0; state < touched.size(); ++state) {
        const Body3D& body = touched[state];
        const CollisionFilter3D filter = body.getFilter();
        hits.clear();
        world.collideContacts(*body.getShape(), body.getTransform(), hits, {.mask = filter.mask, .ignore = skipped});
        for (const ShapeHit3D& hit : hits) {
            const Body3D::Type type = hit.body.getType();
            if (type == Body3D::Type::Dynamic || !filter.canCollide(hit.body.getFilter())) {
                continue;
            }

            const math::Vec3 tangent = tangentOf(hit.normal);
            Support support{.state = state, .center = body.getWorldCenter(), .point = hit.point, .normal = hit.normal, .tangent = tangent, .bitangent = math::Vec3::cross(hit.normal, tangent), .depth = hit.depth, .friction = frictionOf(body, hit.body)};
            if (type == Body3D::Type::Kinematic) {
                support.velocity = hit.body.getVelocityAt(hit.point);
            }

            supports.push_back(support);
        }
    }
}

std::size_t ArticulationContacts3D::stateOf(const PhysicsWorld3D& world, const Body3D& body, ArticulationSolver3D& solver) {
    const auto found = std::ranges::find(touched, body);
    if (found != touched.end()) {
        return static_cast<std::size_t>(found - touched.begin());
    }

    touched.push_back(body);
    gravities.push_back(world.getGravity() * body.getGravityScale());
    return solver.addBody({.linear = body.getLinearVelocity(), .angular = body.getAngularVelocity(), .inverseMass = 1.0F / body.getMass(), .inverseInertia = body.getInverseInertia()});
}

// The bodies of the world rest the same way, so a link and the body under it agree on where they touch.
double ArticulationContacts3D::separationOf(double depth, double slop, double seconds) noexcept {
    if (depth < 0.0) {
        return depth / seconds;
    }

    return kRecovery * std::max(depth - slop, 0.0) / seconds;
}

// The world adds the gravity of a dynamic body before it solves its contacts and joints, as each substep does here.
void ArticulationContacts3D::addRows(ArticulationSolver3D& solver, float slop, float seconds) {
    for (std::size_t state = 0; state < gravities.size(); ++state) {
        solver.changeBody(state).linear += gravities[state] * seconds;
    }

    addSupportRows(solver, slop, seconds);
    const double step = static_cast<double>(seconds);
    for (Contact& contact : contacts) {
        const math::Vec3 point = pointOf(contact.link, contact.local);
        const math::Vec3 surface = contact.other ? pointOf(*contact.other, contact.otherLocal) : contact.point;
        const double depth = static_cast<double>(contact.depth - math::Vec3::dot(contact.normal, point - surface));
        const double target = separationOf(depth, static_cast<double>(slop), step);
        const double infinite = std::numeric_limits<double>::infinity();
        contact.row = addRow(solver, contact, point, contact.normal, {.target = target + static_cast<double>(math::Vec3::dot(contact.normal, contact.velocity)), .lower = 0.0, .upper = infinite, .start = contact.held.normal});
        const double along = static_cast<double>(math::Vec3::dot(contact.tangent, contact.velocity));
        const double across = static_cast<double>(math::Vec3::dot(contact.bitangent, contact.velocity));
        addRow(solver, contact, point, contact.tangent, {.target = along, .normal = contact.row, .friction = contact.friction, .start = contact.held.along});
        addRow(solver, contact, point, contact.bitangent, {.target = across, .normal = contact.row, .friction = contact.friction, .start = contact.held.across});
    }

    addHoldRows(solver, seconds);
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
        const double target = separationOf(depth, static_cast<double>(slop), step);
        support.row = solver.addRow({.target = target + static_cast<double>(math::Vec3::dot(support.normal, support.velocity)), .lower = 0.0, .upper = infinite, .body = partOf(support, support.normal), .start = support.held.normal});
        const double along = static_cast<double>(math::Vec3::dot(support.tangent, support.velocity));
        const double across = static_cast<double>(math::Vec3::dot(support.bitangent, support.velocity));
        solver.addRow({.target = along, .normal = support.row, .friction = support.friction, .body = partOf(support, support.tangent), .start = support.held.along});
        solver.addRow({.target = across, .normal = support.row, .friction = support.friction, .body = partOf(support, support.bitangent), .start = support.held.across});
    }
}

double ArticulationContacts3D::movedAlong(bool turn, math::Vec3 direction, const ArticulationDynamics3D& dynamics, std::size_t joint, math::Vec3 local, const math::Quat& rotation, math::Vec3 start) {
    const Body3D::Transform transform = dynamics.getTransform(joint);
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

    const Body3D::Transform transform = dynamics.getTransform(joint);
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
void ArticulationContacts3D::addHoldRows(ArticulationSolver3D& solver, float seconds) {
    const double step = static_cast<double>(seconds);
    for (Hold& hold : holds) {
        const ArticulationDynamics3D& dynamics = *trees[hold.tree].dynamics;
        const Simulation3D::JointRow& row = hold.row;
        double depth = static_cast<double>(row.depth) - movedAlong(row.turn, row.direction, dynamics, 0, hold.local, hold.rotation, row.point) + hold.moved;
        if (hold.link) {
            depth += movedAlong(row.otherTurn, row.otherDirection, dynamics, *hold.link, hold.linkLocal, hold.linkRotation, row.otherPoint);
        }

        const double moving = hold.state ? 0.0 : otherVelocity(hold, solver);
        ArticulationSolver3D::Row filled{.tree = hold.tree, .target = static_cast<double>(row.velocity) + moving, .lower = static_cast<double>(row.lower) * step, .upper = static_cast<double>(row.upper) * step, .start = hold.held};
        if (row.spring) {
            const Joint3D::Spring& spring = *row.spring;
            const bool frequency = spring.mode == Joint3D::SpringMode::Frequency;
            filled.spring = ArticulationSolver3D::Spring{.frequency = frequency ? static_cast<double>(spring.frequency) : 0.0, .stiffness = frequency ? 0.0 : static_cast<double>(spring.stiffness), .damping = static_cast<double>(spring.damping), .perMass = spring.mode == Joint3D::SpringMode::Acceleration, .depth = depth, .seconds = step};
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

std::size_t ArticulationContacts3D::addRow(ArticulationSolver3D& solver, const Contact& contact, math::Vec3 point, math::Vec3 direction, const ArticulationSolver3D::Row& row) const {
    ArticulationSolver3D::Row filled = row;
    filled.tree = contact.link.tree;
    if (contact.other) {
        filled.otherTree = contact.other->tree;
    }

    if (contact.state) {
        filled.body = ArticulationSolver3D::BodyPart{.body = *contact.state, .direction = direction, .arm = math::Vec3::cross(contact.point - contact.center, direction)};
    }

    const std::size_t index = solver.addRow(filled);
    const ArticulationDynamics3D& dynamics = *trees[contact.link.tree].dynamics;
    const ArticulationDynamics3D::Wrench push{.moment = math::Vec3::cross(point - dynamics.getReference(), direction), .force = direction};
    dynamics.computeRow(contact.link.joint, push, solver.getJacobian(index));
    if (contact.other) {
        const ArticulationDynamics3D& pushed = *trees[contact.other->tree].dynamics;
        const ArticulationDynamics3D::Wrench back{.moment = math::Vec3::cross(point - pushed.getReference(), -direction), .force = -direction};
        pushed.computeRow(contact.other->joint, back, solver.getOtherJacobian(index));
    }

    return index;
}

// The rows of friction of a contact follow its normal row.
ArticulationContacts3D::Held ArticulationContacts3D::heldBy(const ArticulationSolver3D& solver, std::size_t row) {
    return {.normal = solver.getImpulse(row), .along = solver.getImpulse(row + 1), .across = solver.getImpulse(row + 2)};
}

void ArticulationContacts3D::gather(const ArticulationSolver3D& solver, float seconds) {
    for (Contact& contact : contacts) {
        contact.held = heldBy(solver, contact.row);
        contact.impulse += contact.normal * static_cast<float>(contact.held.normal) + contact.tangent * static_cast<float>(contact.held.along) + contact.bitangent * static_cast<float>(contact.held.across);
    }

    for (Support& support : supports) {
        support.held = heldBy(solver, support.row);
        const ArticulationSolver3D::BodyState& state = solver.getBody(support.state);
        const math::Vec3 velocity = state.linear + math::Vec3::cross(state.angular, support.point - support.center);
        support.moved += static_cast<double>(math::Vec3::dot(support.normal, velocity - support.velocity) * seconds);
    }

    for (Hold& hold : holds) {
        hold.held = solver.getImpulse(hold.index);
        hold.impulse += hold.held;
        if (!hold.link) {
            hold.moved += otherVelocity(hold, solver) * static_cast<double>(seconds);
        }
    }
}

// The rows of one joint follow each other, so the load of a joint is the sum of its rows on the body that carries the tree, as forces along the moves and torques around the turns.
void ArticulationContacts3D::push(PhysicsWorld3D& world, float deltaSeconds) {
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

    Simulation3D::Forces load{};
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
