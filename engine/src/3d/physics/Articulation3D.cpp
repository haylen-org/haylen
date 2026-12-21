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
#include "3d/physics/ArticulationSolver3D.hpp"
#include "haylen/3d/physics/Simulation.hpp"
#include "haylen/3d/physics/World.hpp"

namespace haylen::physics3d {

Articulation3D::Articulation3D(World& owner, Options settings) : world(owner), options(std::move(settings)) {
    if (world.isDestroyed()) {
        throw std::logic_error("The 3D physics world was destroyed.");
    }

    check();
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

    const float reach = link.joint == JointType::Spherical ? std::numbers::pi_v<float> : std::numeric_limits<float>::max();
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
            const Body body = world.addBody({.type = Body::Type::Kinematic, .shape = link.shape, .position = link.position, .rotation = link.rotation.getNormalized(), .mass = link.mass, .friction = link.friction, .filter = options.filter});
            world.changeSimulation().setBodyOwner(body.getId(), Simulation::BodyOwner::Articulation);
            links.push_back(body);
        }

        std::vector<ArticulationDynamics3D::Joint> joints;
        joints.reserve(options.links.size());
        for (std::size_t index = 0; index < options.links.size(); ++index) {
            const Link& link = options.links[index];
            const Link* parent = link.parent ? &options.links[*link.parent] : nullptr;
            joints.push_back(ArticulationDynamics3D::describe(link, parent, links[index]));
        }

        const Link& root = options.links.front();
        dynamics = std::make_unique<ArticulationDynamics3D>(std::move(joints), Body::Transform{.position = root.position, .rotation = root.rotation.getNormalized()});
        solver = std::make_unique<ArticulationSolver3D>();
        contacts = std::make_unique<ArticulationContacts3D>();
        forces.assign(dynamics->getDegrees(), 0.0);
        velocities.assign(dynamics->getDegrees(), 0.0);
        hook = world.addStepHook(World::StepPhase::Before, [this](float deltaSeconds) { step(deltaSeconds); });
        ending = world.addDestroyHook([this] { destroy(); });
        origin = world.addOriginHook([this](math::Vec3 offset) { dynamics->shiftOrigin(offset); });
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
    world.removeStepHook(hook);
    world.removeDestroyHook(ending);
    world.removeOriginHook(origin);
    hook = 0;
    ending = 0;
    origin = 0;
    for (const Body& link : links) {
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

Body Articulation3D::getLink(std::size_t index) const {
    requireLink(index);
    return links[index];
}

Articulation3D::JointType Articulation3D::getJointType(std::size_t index) const {
    requireLink(index);
    return options.links[index].joint;
}

float Articulation3D::getJointPosition(std::size_t index) const {
    requireSingle(index);
    return dynamics->getPositions()[dynamics->getPositionOffset(index)];
}

void Articulation3D::setJointPosition(std::size_t index, float value) {
    requireSingle(index);
    if (!std::isfinite(value)) {
        throw std::invalid_argument("The position of a joint of a 3D articulation must be a finite number.");
    }

    dynamics->getPositions()[dynamics->getPositionOffset(index)] = value;
    placeLinks();
}

float Articulation3D::getJointVelocity(std::size_t index) const {
    requireSingle(index);
    return dynamics->getVelocities()[dynamics->getVelocityOffset(index)];
}

void Articulation3D::setJointVelocity(std::size_t index, float value) {
    requireSingle(index);
    if (!std::isfinite(value)) {
        throw std::invalid_argument("The velocity of a joint of a 3D articulation must be a finite number.");
    }

    dynamics->getVelocities()[dynamics->getVelocityOffset(index)] = value;
}

math::Quat Articulation3D::getJointRotation(std::size_t index) const {
    requireSpherical(index);
    const std::span<const float> values = dynamics->getPositions().subspan(dynamics->getPositionOffset(index), 4);
    return {values[0], values[1], values[2], values[3]};
}

void Articulation3D::setJointRotation(std::size_t index, const math::Quat& value) {
    requireSpherical(index);
    if (!std::isfinite(value.x) || !std::isfinite(value.y) || !std::isfinite(value.z) || !std::isfinite(value.w) || value.getLengthSquared() <= 0.0F) {
        throw std::invalid_argument("The rotation of a joint of a 3D articulation must be a quaternion of finite numbers and some length.");
    }

    const math::Quat rotation = value.getNormalized();
    const std::span<float> values = dynamics->getPositions().subspan(dynamics->getPositionOffset(index), 4);
    values[0] = rotation.x;
    values[1] = rotation.y;
    values[2] = rotation.z;
    values[3] = rotation.w;
    placeLinks();
}

math::Vec3 Articulation3D::getJointAngularVelocity(std::size_t index) const {
    requireSpherical(index);
    const std::span<const float> values = dynamics->getVelocities().subspan(dynamics->getVelocityOffset(index), 3);
    return {values[0], values[1], values[2]};
}

void Articulation3D::setJointAngularVelocity(std::size_t index, math::Vec3 value) {
    requireSpherical(index);
    if (!value.isFinite()) {
        throw std::invalid_argument("The angular velocity of a joint of a 3D articulation must be a vector of finite numbers.");
    }

    const std::span<float> values = dynamics->getVelocities().subspan(dynamics->getVelocityOffset(index), 3);
    values[0] = value.x;
    values[1] = value.y;
    values[2] = value.z;
}

void Articulation3D::setJointTarget(std::size_t index, float value) {
    requireSingle(index);
    if (!std::isfinite(value)) {
        throw std::invalid_argument("The target of a joint of a 3D articulation must be a finite number.");
    }

    dynamics->getTargets()[dynamics->getPositionOffset(index)] = value;
}

void Articulation3D::setJointTarget(std::size_t index, const math::Quat& value) {
    requireSpherical(index);
    if (!std::isfinite(value.x) || !std::isfinite(value.y) || !std::isfinite(value.z) || !std::isfinite(value.w) || value.getLengthSquared() <= 0.0F) {
        throw std::invalid_argument("The target of a joint of a 3D articulation must be a quaternion of finite numbers and some length.");
    }

    const math::Quat rotation = value.getNormalized();
    const std::span<float> values = dynamics->getTargets().subspan(dynamics->getPositionOffset(index), 4);
    values[0] = rotation.x;
    values[1] = rotation.y;
    values[2] = rotation.z;
    values[3] = rotation.w;
}

void Articulation3D::applyForce(std::size_t index, math::Vec3 force, std::optional<math::Vec3> point) {
    requireLink(index);
    if (!force.isFinite() || (point && !point->isFinite())) {
        throw std::invalid_argument("The force on a link of a 3D articulation and its point must be vectors of finite numbers.");
    }

    dynamics->applyForce(index, force, point);
}

void Articulation3D::applyTorque(std::size_t index, math::Vec3 torque) {
    requireLink(index);
    if (!torque.isFinite()) {
        throw std::invalid_argument("The torque on a link of a 3D articulation must be a vector of finite numbers.");
    }

    dynamics->applyTorque(index, torque);
}

// Each substep starts from the mass matrix and the forces where the tree stands, takes the damping and springs of its joints implicitly, predicts the velocities without contacts and limits, and then solves the rows of the contacts that the step found and of the limits that the prediction reaches. The links move to the end of the step as kinematic bodies, so the world pushes what they meet on the way.
void Articulation3D::step(float deltaSeconds) {
    const float seconds = deltaSeconds / static_cast<float>(options.substeps);
    const math::Vec3 gravity = world.getGravity();
    const float slop = world.getPenetrationSlop();
    const std::size_t count = dynamics->getDegrees();
    contacts->collect(world, *dynamics, links, options.filter, *solver);
    for (int substep = 0; substep < options.substeps; ++substep) {
        dynamics->update();
        solver->reset(count);
        const std::span<double> matrix = solver->getMatrix();
        dynamics->computeMassMatrix(matrix);
        dynamics->computeForces(gravity, forces);

        const std::span<const float> current = dynamics->getVelocities();
        for (std::size_t row = 0; row < count; ++row) {
            double momentum = 0.0;
            for (std::size_t column = 0; column < count; ++column) {
                momentum += matrix[row * count + column] * static_cast<double>(current[column]);
            }

            velocities[row] = momentum + static_cast<double>(seconds) * forces[row];
        }

        dynamics->addImplicitTerms(matrix, seconds);
        solver->factor();
        solver->solve(velocities);

        contacts->addRows(*solver, *dynamics, slop, seconds);
        dynamics->addLimitRows(*solver, velocities, seconds);
        solver->solveRows(velocities, options.iterations);
        contacts->gather(*solver);
        dynamics->integrate(velocities, seconds);
    }

    contacts->push();
    dynamics->clearForces();
    dynamics->update();
    for (std::size_t index = 0; index < links.size(); ++index) {
        links[index].moveTo(dynamics->getTransform(index), deltaSeconds);
    }
}

void Articulation3D::placeLinks() {
    dynamics->update();
    for (std::size_t index = 0; index < links.size(); ++index) {
        links[index].setTransform(dynamics->getTransform(index));
    }
}

std::size_t Articulation3D::getStateSize() const noexcept {
    return dynamics->getPositions().size() + dynamics->getVelocities().size();
}

void Articulation3D::writeState(std::vector<float>& values) const {
    const std::span<const float> positions = dynamics->getPositions();
    const std::span<const float> speeds = dynamics->getVelocities();
    values.insert(values.end(), positions.begin(), positions.end());
    values.insert(values.end(), speeds.begin(), speeds.end());
}

// The bodies of the links come back with the state of the simulation, so only the tree reads where they stand again.
void Articulation3D::readState(std::span<const float> values) {
    const std::span<float> positions = dynamics->getPositions();
    const std::span<float> speeds = dynamics->getVelocities();
    std::ranges::copy(values.first(positions.size()), positions.begin());
    std::ranges::copy(values.subspan(positions.size(), speeds.size()), speeds.begin());
    dynamics->update();
}

void Articulation3D::mixState(core::Fnv1a<std::uint64_t>& hash) const noexcept {
    for (const std::span<const float> values : {dynamics->getPositions(), dynamics->getVelocities()}) {
        for (const float value : values) {
            hash.mix(std::bit_cast<std::uint32_t>(value));
        }
    }
}

} // namespace haylen::physics3d
