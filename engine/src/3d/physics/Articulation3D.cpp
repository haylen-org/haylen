#include "haylen/3d/physics/Articulation3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <format>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <utility>

#include "3d/physics/ArticulationContacts3D.hpp"
#include "3d/physics/ArticulationDynamics3D.hpp"
#include "3d/physics/ArticulationIslands3D.hpp"
#include "3d/physics/ArticulationSolver3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/Simulation3D.hpp"
#include "haylen/3d/physics/Simulation3DClient.hpp"
#include "haylen/math/AngleLimit.hpp"
#include "haylen/math/Mat3.hpp"

namespace haylen::physics3d {

Articulation3D::Articulation3D(PhysicsWorld3D& owner, Options settings) : world(owner), options(std::move(settings)) {
    if (world.isDestroyed()) {
        throw std::logic_error("The 3D physics world was destroyed.");
    }

    check();
    world.requireCapability(world.getCapabilities().articulations, Simulation3DClient::kWithoutArticulations);
    world.requireCapability(world.getCapabilities().ignoredPairs, Simulation3DClient::kWithoutIgnoredPairs);
    world.requireCapability(world.getCapabilities().shapeQueries, Simulation3DClient::kWithoutShapeQueries);
    build();
}

Articulation3D::~Articulation3D() {
    destroy();
}

void Articulation3D::check() const {
    if (options.links.empty()) {
        throw std::invalid_argument("A 3D articulation needs the option \"links\", the links of its tree from the root down.");
    }

    if (options.links.size() > kMaxLinks) {
        throw std::invalid_argument(std::format("A 3D articulation holds at most {} \"links\", and it has {}.", kMaxLinks, options.links.size()));
    }

    if (options.substeps < 1 || options.substeps > kMaxSubsteps || options.iterations < 1 || options.iterations > kMaxIterations) {
        throw std::invalid_argument(std::format("The \"substeps\" of a 3D articulation go from 1 to {}, and its \"iterations\" from 1 to {}.", kMaxSubsteps, kMaxIterations));
    }

    for (std::size_t index = 0; index < options.links.size(); ++index) {
        checkLink(index, options.links[index]);
    }

    if (!options.parent) {
        return;
    }

    const Body3D& parent = *options.parent;
    if (parent.getWorldKey() != world.getKey() || !parent.isValid()) {
        throw std::invalid_argument("The \"parent\" of a 3D articulation must be a live body of its world, which carries the root of the tree. A root that holds to the world needs no parent.");
    }

    if (options.links.front().joint == JointType::Free) {
        throw std::invalid_argument("The root of a 3D articulation that hangs from a \"parent\" needs a joint to it, such as \"fixed\", \"revolute\" or \"spherical\", instead of \"free\".");
    }
}

// Links count from one in the sentences, as a list of Lua does.
void Articulation3D::checkLink(std::size_t index, const Link& link) const {
    const std::size_t number = index + 1;
    if (index == 0 && link.parent) {
        throw std::invalid_argument("The first link of a 3D articulation is its root, which has no \"parent\".");
    }

    if (index > 0 && (!link.parent || *link.parent >= index)) {
        throw std::invalid_argument(std::format("Link {} of a 3D articulation needs a \"parent\" listed before it, since only the first link is the root.", number));
    }

    if (index > 0 && link.joint == JointType::Free) {
        throw std::invalid_argument(std::format("Link {} of a 3D articulation has a \"free\" joint, which only the root takes.", number));
    }

    if (link.shape == nullptr || !link.shape->isSolid()) {
        throw std::invalid_argument(std::format("Link {} of a 3D articulation needs a \"shape\" with a volume, such as a box, a capsule or a convex hull.", number));
    }

    const bool rotation = std::isfinite(link.rotation.x) && std::isfinite(link.rotation.y) && std::isfinite(link.rotation.z) && std::isfinite(link.rotation.w) && link.rotation.getLengthSquared() > 0.0F;
    if (!rotation) {
        throw std::invalid_argument(std::format("Link {} of a 3D articulation needs a \"rotation\" of finite numbers and some length.", number));
    }

    const bool turns = link.joint == JointType::Revolute || link.joint == JointType::Prismatic || link.joint == JointType::Spherical;
    if (!link.position.isFinite() || !link.point.isFinite() || !link.axis.isFinite() || (turns && link.axis.getLength() <= 0.0F)) {
        throw std::invalid_argument(std::format("Link {} of a 3D articulation needs a finite \"position\" and \"point\" and an \"axis\" of some length.", number));
    }

    for (const float value : {link.damping, link.stiffness, link.friction}) {
        if (!std::isfinite(value) || value < 0.0F) {
            throw std::invalid_argument(std::format("Link {} of a 3D articulation needs a \"damping\", a \"stiffness\" and a \"friction\" of zero or more.", number));
        }
    }

    const bool limited = link.lower || link.upper || link.swingLimit;
    if (!turns && (limited || link.damping > 0.0F || link.stiffness > 0.0F)) {
        throw std::invalid_argument(std::format("Link {} of a 3D articulation has a \"{}\" joint, which takes no limits, damping or stiffness.", number, core::EnumNames<JointType>::name(link.joint)));
    }

    if (link.joint != JointType::Spherical && link.swingLimit) {
        throw std::invalid_argument(std::format("Link {} of a 3D articulation has a \"swingLimit\", which only a spherical joint takes.", number));
    }

    const float reach = link.joint == JointType::Spherical ? math::AngleLimit::halfTurn().getWritten() : std::numeric_limits<float>::max();
    for (const std::optional<float>& limit : {link.lower, link.upper}) {
        if (limit && (!std::isfinite(*limit) || std::abs(*limit) > reach)) {
            throw std::invalid_argument(std::format("Link {} of a 3D articulation needs a finite \"lower\" and \"upper\", within half a turn either way for a spherical joint.", number));
        }
    }

    if (link.lower && link.upper && *link.lower > *link.upper) {
        throw std::invalid_argument(std::format("Link {} of a 3D articulation has a \"lower\" limit above its \"upper\" limit.", number));
    }

    if (link.swingLimit && (!std::isfinite(*link.swingLimit) || *link.swingLimit <= 0.0F || *link.swingLimit >= std::numbers::pi_v<float>)) {
        throw std::invalid_argument(std::format("Link {} of a 3D articulation needs a \"swingLimit\" above zero and below half a turn.", number));
    }
}

void Articulation3D::build() {
    try {
        links.reserve(options.links.size());
        for (const Link& link : options.links) {
            const Body3D body = world.addBody({.type = Body3D::Type::Kinematic, .shape = link.shape, .position = link.position, .rotation = link.rotation.getNormalized(), .mass = link.mass, .friction = link.friction, .filter = options.filter});
            Simulation3D& simulation = world.changeSimulation();
            simulation.setBodyOwner(body.getId(), Simulation3D::BodyOwner::Articulation);
            for (const Body3D& other : links) {
                simulation.addIgnoredPair(body.getId(), other.getId());
            }

            if (options.parent) {
                simulation.addIgnoredPair(body.getId(), options.parent->getId());
            }

            links.push_back(body);
        }

        ignored = links;
        if (options.parent) {
            ignored.push_back(*options.parent);
        }

        // A root that hangs from a parent joins it below a free joint that moves with the mass of the parent, so every joint of the tree moves one place down.
        std::vector<ArticulationDynamics3D::Joint> joints;
        joints.reserve(options.links.size() + 1);
        std::optional<Body3D::Transform> top;
        if (options.parent) {
            joints.push_back(ArticulationDynamics3D::describeBase(*options.parent));
            top = options.parent->getTransform();
        }

        for (std::size_t index = 0; index < options.links.size(); ++index) {
            const Link& link = options.links[index];
            const std::optional<Body3D::Transform> parent = link.parent ? std::optional(Body3D::Transform{.position = options.links[*link.parent].position, .rotation = options.links[*link.parent].rotation}) : top;
            ArticulationDynamics3D::Joint joint = ArticulationDynamics3D::describe(link, parent, links[index]);
            joint.parent = link.parent ? std::optional(jointOf(*link.parent)) : (options.parent ? std::optional<std::size_t>(0) : std::nullopt);
            joints.push_back(joint);
        }

        const Link& root = options.links.front();
        dynamics = std::make_unique<ArticulationDynamics3D>(std::move(joints), top.value_or(Body3D::Transform{.position = root.position, .rotation = root.rotation.getNormalized()}));
        if (options.parent) {
            const Body3D& parent = *options.parent;
            givenLinear = parent.getLinearVelocity();
            givenAngular = parent.getAngularVelocity();
            dynamics->setFree(0, *top, givenAngular, parent.getVelocityAt(top->position));
            dynamics->update();
        }
        forces.assign(dynamics->getDegrees(), 0.0);
        ending = world.addDestroyHook([this] { destroy(); });
        origin = world.addOriginHook([this](math::Vec3 offset) { dynamics->shiftOrigin(offset); });
        if (world.articulationIslands == nullptr) {
            world.articulationIslands = std::make_unique<ArticulationIslands3D>();
        }

        world.articulations.push_back(this);
    } catch (...) {
        destroy();
        throw;
    }
}

// The links belong to the articulation, so it takes them out of the simulation itself.
void Articulation3D::destroy() noexcept {
    if (destroyed) {
        return;
    }

    destroyed = true;
    std::erase(world.articulations, this);
    ending.disconnect();
    origin.disconnect();
    for (std::size_t index = 0; index < links.size(); ++index) {
        const Body3D& link = links[index];
        for (std::size_t other = 0; other < index; ++other) {
            world.changeSimulation().removeIgnoredPair(link.getId(), links[other].getId());
        }

        if (options.parent) {
            world.changeSimulation().removeIgnoredPair(link.getId(), options.parent->getId());
        }

        if (link.isValid()) {
            world.changeSimulation().destroyBody(link.getId());
            world.forgetBody(link.getId());
        }
    }
}

bool Articulation3D::isValid() const noexcept {
    return !destroyed;
}

void Articulation3D::requireLive() const {
    if (!isValid()) {
        throw std::logic_error("The 3D articulation was destroyed.");
    }
}

void Articulation3D::requireLink(std::size_t index) const {
    requireLive();
    if (index >= links.size()) {
        throw std::out_of_range(std::format("The 3D articulation has {} links, so it has no link {}, counting from one.", links.size(), index + 1));
    }
}

void Articulation3D::requireSingle(std::size_t index) const {
    requireLink(index);
    const JointType type = options.links[index].joint;
    if (type != JointType::Revolute && type != JointType::Prismatic) {
        throw std::logic_error("Only a revolute or prismatic joint of a 3D articulation has a position and a velocity of its own. Read a spherical joint with its rotation.");
    }
}

void Articulation3D::requireSpherical(std::size_t index) const {
    requireLink(index);
    if (options.links[index].joint != JointType::Spherical) {
        throw std::logic_error("Only a spherical joint of a 3D articulation has a rotation and an angular velocity of its own.");
    }
}

Body3D Articulation3D::getLink(std::size_t index) const {
    requireLink(index);
    return links[index];
}

Articulation3D::JointType Articulation3D::getJointType(std::size_t index) const {
    requireLink(index);
    return options.links[index].joint;
}

float Articulation3D::getJointPosition(std::size_t index) const {
    requireSingle(index);
    return dynamics->getPositions()[dynamics->getPositionOffset(jointOf(index))];
}

void Articulation3D::setJointPosition(std::size_t index, float value) {
    requireSingle(index);
    if (!std::isfinite(value)) {
        throw std::invalid_argument("The position of a joint of a 3D articulation must be a finite number.");
    }

    dynamics->getPositions()[dynamics->getPositionOffset(jointOf(index))] = value;
    placeLinks();
    wake();
}

float Articulation3D::getJointVelocity(std::size_t index) const {
    requireSingle(index);
    return dynamics->getVelocities()[dynamics->getVelocityOffset(jointOf(index))];
}

void Articulation3D::setJointVelocity(std::size_t index, float value) {
    requireSingle(index);
    if (!std::isfinite(value)) {
        throw std::invalid_argument("The velocity of a joint of a 3D articulation must be a finite number.");
    }

    dynamics->getVelocities()[dynamics->getVelocityOffset(jointOf(index))] = value;
    wake();
}

math::Quat Articulation3D::getJointRotation(std::size_t index) const {
    requireSpherical(index);
    const std::span<const float> values = dynamics->getPositions().subspan(dynamics->getPositionOffset(jointOf(index)), 4);
    return {values[0], values[1], values[2], values[3]};
}

void Articulation3D::setJointRotation(std::size_t index, const math::Quat& value) {
    requireSpherical(index);
    if (!std::isfinite(value.x) || !std::isfinite(value.y) || !std::isfinite(value.z) || !std::isfinite(value.w) || value.getLengthSquared() <= 0.0F) {
        throw std::invalid_argument("The rotation of a joint of a 3D articulation must be a quaternion of finite numbers and some length.");
    }

    const math::Quat rotation = value.getNormalized();
    const std::span<float> values = dynamics->getPositions().subspan(dynamics->getPositionOffset(jointOf(index)), 4);
    values[0] = rotation.x;
    values[1] = rotation.y;
    values[2] = rotation.z;
    values[3] = rotation.w;
    placeLinks();
    wake();
}

math::Vec3 Articulation3D::getJointAngularVelocity(std::size_t index) const {
    requireSpherical(index);
    const std::span<const float> values = dynamics->getVelocities().subspan(dynamics->getVelocityOffset(jointOf(index)), 3);
    return {values[0], values[1], values[2]};
}

void Articulation3D::setJointAngularVelocity(std::size_t index, math::Vec3 value) {
    requireSpherical(index);
    if (!value.isFinite()) {
        throw std::invalid_argument("The angular velocity of a joint of a 3D articulation must be a vector of finite numbers.");
    }

    const std::span<float> values = dynamics->getVelocities().subspan(dynamics->getVelocityOffset(jointOf(index)), 3);
    values[0] = value.x;
    values[1] = value.y;
    values[2] = value.z;
    wake();
}

void Articulation3D::setJointTarget(std::size_t index, float value) {
    requireSingle(index);
    if (!std::isfinite(value)) {
        throw std::invalid_argument("The target of a joint of a 3D articulation must be a finite number.");
    }

    dynamics->getTargets()[dynamics->getPositionOffset(jointOf(index))] = value;
    wake();
}

void Articulation3D::setJointTarget(std::size_t index, const math::Quat& value) {
    requireSpherical(index);
    if (!std::isfinite(value.x) || !std::isfinite(value.y) || !std::isfinite(value.z) || !std::isfinite(value.w) || value.getLengthSquared() <= 0.0F) {
        throw std::invalid_argument("The target of a joint of a 3D articulation must be a quaternion of finite numbers and some length.");
    }

    const math::Quat rotation = value.getNormalized();
    const std::span<float> values = dynamics->getTargets().subspan(dynamics->getPositionOffset(jointOf(index)), 4);
    values[0] = rotation.x;
    values[1] = rotation.y;
    values[2] = rotation.z;
    values[3] = rotation.w;
    wake();
}

void Articulation3D::applyForce(std::size_t index, math::Vec3 force, std::optional<math::Vec3> point, bool wakes) {
    requireLink(index);
    if (!force.isFinite() || (point && !point->isFinite())) {
        throw std::invalid_argument("The force on a link of a 3D articulation and its point must be vectors of finite numbers.");
    }

    if (wakes) {
        wake();
    }

    if (awake) {
        dynamics->applyForce(jointOf(index), force, point);
    }
}

void Articulation3D::applyTorque(std::size_t index, math::Vec3 torque, bool wakes) {
    requireLink(index);
    if (!torque.isFinite()) {
        throw std::invalid_argument("The torque on a link of a 3D articulation must be a vector of finite numbers.");
    }

    if (wakes) {
        wake();
    }

    if (awake) {
        dynamics->applyTorque(jointOf(index), torque);
    }
}

void Articulation3D::requireFreeRoot() const {
    requireLive();
    if (options.links.front().joint != JointType::Free) {
        throw std::logic_error("Only the free root of a 3D articulation moves where the app places it. A root of another joint follows the world or its parent.");
    }
}

Body3D::Transform Articulation3D::getRootTransform() const {
    requireLive();
    return dynamics->getTransform(jointOf(0));
}

void Articulation3D::setRootTransform(const Body3D::Transform& value) {
    requireFreeRoot();
    const math::Quat& rotation = value.rotation;
    const bool turns = std::isfinite(rotation.x) && std::isfinite(rotation.y) && std::isfinite(rotation.z) && std::isfinite(rotation.w) && rotation.getLengthSquared() > 0.0F;
    if (!value.position.isFinite() || !turns) {
        throw std::invalid_argument("The root of a 3D articulation needs a finite position and a rotation of finite numbers and some length.");
    }

    const ArticulationDynamics3D::Twist motion = dynamics->getMotion(0);
    dynamics->setFree(0, {.position = value.position, .rotation = rotation.getNormalized()}, motion.angular, motion.linear);
    placeLinks();
    wake();
}

math::Vec3 Articulation3D::getRootLinearVelocity() const {
    requireLive();
    return dynamics->getPointVelocity(jointOf(0), dynamics->getCenter(jointOf(0)));
}

// The free root keeps the velocity of its origin, which the velocity of its center of mass gives through its angular velocity.
void Articulation3D::setRootLinearVelocity(math::Vec3 value) {
    requireFreeRoot();
    if (!value.isFinite()) {
        throw std::invalid_argument("The linear velocity of the root of a 3D articulation must be a vector of finite numbers.");
    }

    const Body3D::Transform transform = dynamics->getTransform(0);
    const math::Vec3 angular = dynamics->getMotion(0).angular;
    dynamics->setFree(0, transform, angular, value - math::Vec3::cross(angular, dynamics->getCenter(0) - transform.position));
    dynamics->update();
    wake();
}

math::Vec3 Articulation3D::getRootAngularVelocity() const {
    requireLive();
    return dynamics->getMotion(jointOf(0)).angular;
}

void Articulation3D::setRootAngularVelocity(math::Vec3 value) {
    requireFreeRoot();
    if (!value.isFinite()) {
        throw std::invalid_argument("The angular velocity of the root of a 3D articulation must be a vector of finite numbers.");
    }

    const Body3D::Transform transform = dynamics->getTransform(0);
    const math::Vec3 center = dynamics->getCenter(0);
    const math::Vec3 linear = dynamics->getPointVelocity(0, center);
    dynamics->setFree(0, transform, value, linear - math::Vec3::cross(value, center - transform.position));
    dynamics->update();
    wake();
}

bool Articulation3D::isAwake() const {
    requireLive();
    return awake;
}

void Articulation3D::setAwake(bool value) {
    requireLive();
    if (value) {
        wake();
        return;
    }

    stop();
    restLinks();
}

void Articulation3D::wake() noexcept {
    awake = true;
    sleepTime = 0.0F;
}

void Articulation3D::stop() {
    awake = false;
    sleepTime = 0.0F;
    givenLinear = {};
    givenAngular = {};
    dynamics->clearVelocities();
    dynamics->clearForces();
}

void Articulation3D::restLinks() {
    for (Body3D& link : links) {
        link.setAwake(false);
    }
}

void Articulation3D::settle() {
    if (awake && options.parent && !hasParent()) {
        setAwake(false);
    }
}

bool Articulation3D::prepare() {
    const bool carried = !options.parent || hasParent();
    if (!carried || (!awake && !isDisturbed())) {
        return false;
    }

    if (!awake) {
        wake();
    }

    return true;
}

math::Box3D Articulation3D::getBounds() const {
    math::Box3D bounds = links.front().getBounds();
    for (const Body3D& link : links) {
        bounds = bounds.merged(link.getBounds());
    }

    return bounds;
}

math::Box3D Articulation3D::getReach() const {
    math::Box3D bounds = getBounds();
    if (options.parent && isParentDynamic()) {
        bounds = bounds.merged(options.parent->getBounds());
    }

    return bounds.expanded(world.getSpeculativeContactDistance());
}

bool Articulation3D::canMeet(const Articulation3D& other) const {
    const bool parentMeets = options.parent && options.parent->getFilter().canCollide(other.options.filter);
    const bool otherParentMeets = other.options.parent && other.options.parent->getFilter().canCollide(options.filter);
    const bool parentsMeet = options.parent && other.options.parent && options.parent->getFilter().canCollide(other.options.parent->getFilter());
    return options.filter.canCollide(other.options.filter) || parentMeets || otherParentMeets || parentsMeet;
}

bool Articulation3D::sharesParent(const Articulation3D& other) const {
    return options.parent && options.parent == other.options.parent && isParentDynamic();
}

// A base that a kinematic or static parent carries holds the velocities of the parent, and a dynamic parent moves in the same solve with its contacts.
void Articulation3D::start(float deltaSeconds) {
    if (options.parent && isParentDynamic()) {
        readDynamicParent(deltaSeconds);
    } else if (options.parent) {
        readCarrier();
    }

    startTransform = dynamics->getTransform(0);
    startCenter = dynamics->getCenter(0);
}

void Articulation3D::join(ArticulationContacts3D& contacts) const {
    const bool dynamicParent = options.parent && isParentDynamic();
    contacts.addTree({.dynamics = dynamics.get(), .links = links, .firstJoint = jointOf(0), .base = dynamicParent ? options.parent : std::nullopt});
}

void Articulation3D::collect(ArticulationContacts3D& contacts, ArticulationSolver3D& solver, std::size_t tree) {
    for (std::size_t index = 0; index < links.size(); ++index) {
        contacts.collect(world, tree, links[index], jointOf(index), ignored, options.filter, solver);
    }

    if (!options.parent || !isParentDynamic()) {
        return;
    }

    if (!options.parent->isSensor()) {
        contacts.collect(world, tree, *options.parent, 0, ignored, options.parent->getFilter(), solver);
    }

    contacts.collectJoints(world, tree, solver);
}

// The substep starts from the mass matrix and the forces where the tree stands, takes the damping and springs of its joints implicitly and predicts the velocities without contacts and limits.
void Articulation3D::predict(ArticulationSolver3D& solver, std::span<double> velocities, float seconds) {
    const std::size_t count = dynamics->getDegrees();
    const std::size_t tree = solver.addTree(count);
    const std::span<double> matrix = solver.getMatrix(tree);
    const std::span<double> predicted = solver.velocitiesOf(tree, velocities);
    dynamics->update();
    dynamics->computeMassMatrix(matrix);
    dynamics->computeForces(world.getGravity(), forces);

    const std::span<const float> current = dynamics->getVelocities();
    for (std::size_t row = 0; row < count; ++row) {
        double momentum = 0.0;
        for (std::size_t column = 0; column < count; ++column) {
            momentum += matrix[row * count + column] * static_cast<double>(current[column]);
        }

        predicted[row] = momentum + static_cast<double>(seconds) * forces[row];
    }

    dynamics->addImplicitTerms(matrix, seconds);
    if (options.parent && !isParentDynamic()) {
        solver.prescribe(tree, held, predicted);
    }

    solver.factor(tree);
    solver.solve(tree, predicted);
}

void Articulation3D::addLimits(ArticulationSolver3D& solver, std::size_t tree, std::span<double> velocities, float seconds) const {
    dynamics->addLimitRows(solver, tree, solver.velocitiesOf(tree, velocities), seconds);
}

void Articulation3D::integrate(std::span<const double> solved, float seconds) {
    dynamics->integrate(solved, seconds);
}

void Articulation3D::finish(float deltaSeconds) {
    dynamics->clearForces();
    dynamics->update();
    const bool dynamicParent = options.parent && isParentDynamic();
    if (dynamicParent) {
        placeBase(deltaSeconds, startTransform, startCenter, dynamics->getMotion(0).angular, dynamics->getPointVelocity(0, dynamics->getCenter(0)));
    } else if (options.parent) {
        placeBase(deltaSeconds, startTransform, startCenter, options.parent->getAngularVelocity(), options.parent->getLinearVelocity());
    }

    dynamics->update();
    if (dynamicParent) {
        moveParent(deltaSeconds);
    }
}

// The links move to the end of the step as kinematic bodies, so the world pushes what they meet on the way.
void Articulation3D::moveLinks(float deltaSeconds) {
    for (std::size_t index = 0; index < links.size(); ++index) {
        links[index].moveTo(dynamics->getTransform(jointOf(index)), deltaSeconds);
    }
}

std::size_t Articulation3D::getDegrees() const noexcept {
    return dynamics->getDegrees();
}

bool Articulation3D::hasParent() const {
    return options.parent->isValid() && options.parent->isEnabled();
}

bool Articulation3D::isParentElsewhere() const {
    const Body3D::Transform base = dynamics->getTransform(0);
    const Body3D::Transform stands = options.parent->getTransform();
    return math::Vec3::distance(base.position, stands.position) > kStillDistance || std::abs(math::Quat::dot(base.rotation, stands.rotation)) < 1.0F - kStillTurn;
}

bool Articulation3D::isParentDynamic() const {
    return options.parent->getType() == Body3D::Type::Dynamic;
}

// The tree keeps the velocity that it found for the base, and the parent keeps the velocity that the tree gave it unless something acts on it, so what the world and the app did to the parent since then, such as a push or the water it floats in, reaches the whole tree as a push at the center of mass of the parent. The forces of pushes for this step move from the parent to the tree, so the step of the world does not apply them a second time, and the gravity of the world reaches the parent through the solve with the share that its gravity scale adds or takes away.
void Articulation3D::readDynamicParent(float deltaSeconds) {
    const Body3D& parent = *options.parent;
    const Body3D::Transform transform = parent.getTransform();
    const math::Vec3 center = parent.getWorldCenter();
    const float mass = parent.getMass();
    const math::Vec3 inertia = parent.getInertia();
    const math::Vec3 angular = dynamics->getMotion(0).angular;
    const math::Vec3 linear = dynamics->getPointVelocity(0, dynamics->getCenter(0));
    dynamics->setMass(0, mass, inertia, parent.getCenterOfMass());
    dynamics->setFree(0, transform, angular, linear - math::Vec3::cross(angular, center - transform.position));
    dynamics->update();

    const math::Mat3 turn = transform.rotation.toMatrix();
    const math::Mat3 rotational = turn * math::Mat3::scaling(inertia) * turn.getTransposed();
    const math::Vec3 pushed = (parent.getLinearVelocity() - givenLinear) * (mass / deltaSeconds);
    const math::Vec3 turned = rotational * ((parent.getAngularVelocity() - givenAngular) / deltaSeconds);
    const Simulation3D::Forces taken = world.changeSimulation().takeBodyForces(parent.getId());
    const math::Vec3 weight = world.getGravity() * ((parent.getGravityScale() - 1.0F) * mass);
    dynamics->applyForce(0, pushed + taken.force + weight, std::nullopt);
    dynamics->applyTorque(0, turned + taken.torque);
}

// The base keeps the velocities that it had until the first substep, which gives the tree the change to those of the parent.
void Articulation3D::readCarrier() {
    const Body3D& parent = *options.parent;
    const Body3D::Transform transform = parent.getTransform();
    const std::span<const float> current = dynamics->getVelocities();
    dynamics->setFree(0, transform, {current[0], current[1], current[2]}, {current[3], current[4], current[5]});
    dynamics->update();

    const math::Vec3 angular = parent.getAngularVelocity();
    const math::Vec3 linear = parent.getVelocityAt(transform.position);
    held = {angular.x, angular.y, angular.z, linear.x, linear.y, linear.z};
    givenLinear = parent.getLinearVelocity();
    givenAngular = angular;
}

// A body moves its center of mass along its velocity and turns around it by its angular velocity over a step of the world, so the base that stands where the parent does at the start of the step lands where the step of the world takes the parent, with the links that hang from it.
void Articulation3D::placeBase(float deltaSeconds, const Body3D::Transform& start, math::Vec3 parentCenter, math::Vec3 angular, math::Vec3 linear) {
    const math::Vec3 center = parentCenter + linear * deltaSeconds;
    const math::Vec3 turn = angular * deltaSeconds;
    const float angle = turn.getLength();
    const math::Quat rotation = angle > 0.0F ? (math::Quat::fromAxisAngle(turn / angle, angle) * start.rotation).getNormalized() : start.rotation;
    const math::Vec3 position = center - rotation.rotate(options.parent->getCenterOfMass());
    dynamics->setFree(0, {.position = position, .rotation = rotation}, angular, linear + math::Vec3::cross(angular, position - center));
}

// The step of the world adds the gravity of the parent to the velocity it holds before it moves it, so the parent lands where the tree put the base.
void Articulation3D::moveParent(float deltaSeconds) {
    Body3D& parent = *options.parent;
    givenAngular = dynamics->getMotion(0).angular;
    givenLinear = dynamics->getPointVelocity(0, dynamics->getCenter(0));
    const math::Vec3 fall = world.getGravity() * (parent.getGravityScale() * deltaSeconds);
    parent.setLinearVelocity(givenLinear - fall);
    parent.setAngularVelocity(givenAngular);
    parent.setAwake(true);
}

// The world wakes the bodies that a body held once it leaves or changes, and the links are among them, so a tree that slept on the ground falls once the ground goes.
bool Articulation3D::isDisturbed() {
    const bool woken = std::ranges::any_of(links, [](const Body3D& link) { return link.isAwake(); });
    if (woken || (options.parent && (options.parent->isAwake() || isParentElsewhere()))) {
        return true;
    }

    world.queryBox(getBounds().expanded(world.getSpeculativeContactDistance()), nearby, {.mask = options.filter.mask, .ignore = ignored});
    for (const Body3D& body : nearby) {
        if (body.getType() != Body3D::Type::Static && body.isAwake() && options.filter.canCollide(body.getFilter())) {
            return true;
        }
    }

    return false;
}

// A point of a link moves at most as fast as its center of mass and its turn at the reach of its bounds, as the bodies of the world measure it.
bool Articulation3D::countSleep(float deltaSeconds) {
    if (!options.sleepEnabled || !world.isSleepEnabled()) {
        sleepTime = 0.0F;
        return false;
    }

    const float limit = world.getSleepVelocity();
    for (std::size_t index = 0; index < links.size(); ++index) {
        const std::size_t joint = jointOf(index);
        const float reach = links[index].getBounds().getHalfExtents().getLength();
        const float speed = dynamics->getPointVelocity(joint, dynamics->getCenter(joint)).getLength() + dynamics->getMotion(joint).angular.getLength() * reach;
        if (speed > limit) {
            sleepTime = 0.0F;
            return false;
        }
    }

    sleepTime += deltaSeconds;
    return sleepTime >= world.getTimeBeforeSleep();
}

void Articulation3D::fallAsleep() {
    stop();
    if (options.parent && isParentDynamic()) {
        options.parent->setAwake(false);
    }
}

void Articulation3D::placeLinks() {
    dynamics->update();
    for (std::size_t index = 0; index < links.size(); ++index) {
        links[index].setTransform(dynamics->getTransform(jointOf(index)));
    }
}

std::size_t Articulation3D::getStateSize() const noexcept {
    return dynamics->getPositions().size() + dynamics->getVelocities().size() + dynamics->getTargets().size() + kParentStateSize + kSleepStateSize;
}

void Articulation3D::writeState(std::vector<float>& values) const {
    const std::span<const float> positions = dynamics->getPositions();
    const std::span<const float> speeds = dynamics->getVelocities();
    const std::span<const float> targets = std::as_const(*dynamics).getTargets();
    values.insert(values.end(), positions.begin(), positions.end());
    values.insert(values.end(), speeds.begin(), speeds.end());
    values.insert(values.end(), targets.begin(), targets.end());
    for (const math::Vec3 given : {givenLinear, givenAngular}) {
        values.push_back(given.x);
        values.push_back(given.y);
        values.push_back(given.z);
    }

    values.push_back(sleepTime);
    values.push_back(awake ? 1.0F : 0.0F);
}

// The bodies of the links come back with the state of the simulation, so only the tree reads where they stand again.
void Articulation3D::readState(std::span<const float> values) {
    const std::span<float> positions = dynamics->getPositions();
    const std::span<float> speeds = dynamics->getVelocities();
    const std::span<float> targets = dynamics->getTargets();
    std::ranges::copy(values.first(positions.size()), positions.begin());
    std::ranges::copy(values.subspan(positions.size(), speeds.size()), speeds.begin());
    std::ranges::copy(values.subspan(positions.size() + speeds.size(), targets.size()), targets.begin());
    const std::span<const float> given = values.subspan(positions.size() + speeds.size() + targets.size(), kParentStateSize);
    givenLinear = {given[0], given[1], given[2]};
    givenAngular = {given[3], given[4], given[5]};
    const std::span<const float> sleep = values.last(kSleepStateSize);
    sleepTime = sleep[0];
    awake = sleep[1] != 0.0F;
    dynamics->update();
}

void Articulation3D::mixState(core::Fnv1a<std::uint64_t>& hash) const noexcept {
    for (const std::span<const float> values : {dynamics->getPositions(), dynamics->getVelocities()}) {
        for (const float value : values) {
            hash.mix(std::bit_cast<std::uint32_t>(value));
        }
    }

    for (const math::Vec3 given : {givenLinear, givenAngular}) {
        hash.mix(std::bit_cast<std::uint32_t>(given.x));
        hash.mix(std::bit_cast<std::uint32_t>(given.y));
        hash.mix(std::bit_cast<std::uint32_t>(given.z));
    }

    hash.mix(std::bit_cast<std::uint32_t>(sleepTime));
    hash.mix(static_cast<std::uint64_t>(awake));
}

} // namespace haylen::physics3d
