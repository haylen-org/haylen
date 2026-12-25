#include "haylen/2d/physics/Grabber2D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

#include "2d/physics/ValueValidator2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/Simulation2D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::physics2d {

Grabber2D::Grabber2D(PhysicsWorld2D& owner, const Options& settings) : world(owner) {
    setPickRadius(settings.pickRadius);
    setStrength(settings.strength);
    setHertz(settings.hertz);
    setDampingRatio(settings.dampingRatio);
    options.mask = settings.mask;
}

Grabber2D::~Grabber2D() {
    release();
}

void Grabber2D::setPickRadius(float value) {
    if (!std::isfinite(value) || value < 0.0F) {
        throw std::invalid_argument("A grabber needs a finite pick radius of zero or more.");
    }

    options.pickRadius = value;
}

void Grabber2D::setStrength(float value) {
    options.strength = ValueValidator2D::checkPositive(value, "A grabber needs a positive strength, stiffness and damping ratio.");
    if (isHolding()) {
        joint.setMotor({.maxForce = getPull(held)});
    }
}

void Grabber2D::setHertz(float value) {
    options.hertz = ValueValidator2D::checkPositive(value, "A grabber needs a positive strength, stiffness and damping ratio.");
    if (isHolding()) {
        joint.setSpring({.frequency = options.hertz, .damping = options.dampingRatio});
    }
}

void Grabber2D::setDampingRatio(float value) {
    options.dampingRatio = ValueValidator2D::checkPositive(value, "A grabber needs a positive strength, stiffness and damping ratio.");
    if (isHolding()) {
        joint.setSpring({.frequency = options.hertz, .damping = options.dampingRatio});
    }
}

float Grabber2D::getPull(const Body2D& body) const {
    return options.strength * getConnectedMass(body) * math::Math::kStandardGravity * world.getPixelsPerMeter();
}

float Grabber2D::getConnectedMass(const Body2D& body) const {
    const Simulation2D& simulation = world.getSimulation();
    std::vector<Simulation2D::BodyId> pending{body.getId()};
    std::vector<Simulation2D::BodyId> seen{body.getId()};
    std::vector<Simulation2D::JointId> joints;
    float mass = 0.0F;
    while (!pending.empty()) {
        const Simulation2D::BodyId current = pending.back();
        pending.pop_back();
        mass += Body2D(&world, current).getMass();
        simulation.collectBodyJoints(current, joints);

        for (const Simulation2D::JointId link : joints) {
            const auto [first, second] = simulation.getJointBodies(link);
            if (!second || !simulation.isJointEnabled(link)) {
                continue;
            }

            const Simulation2D::BodyId other = first == current ? *second : first;
            if (simulation.getBodyType(other) == Body2D::Type::Dynamic && std::ranges::find(seen, other) == seen.end()) {
                seen.push_back(other);
                pending.push_back(other);
            }
        }
    }

    return mass;
}

std::optional<Body2D> Grabber2D::grab(math::Vec2 point) {
    world.pick(point, options.pickRadius, picked, {.mask = options.mask});
    release();

    const Simulation2D& simulation = world.getSimulation();
    for (const Body2D& body : picked) {
        if (body.getType() != Body2D::Type::Dynamic) {
            continue;
        }

        // A point outside the body takes it by the nearest point of its solid parts, so the pull never jumps.
        const std::optional<math::Vec2> grip = simulation.getClosestPoint(body.getId(), point);
        if (!grip) {
            continue;
        }

        const math::Vec2 hold = *grip;

        const Joint2D::Options pull{.point = hold, .motor = {.maxForce = getPull(body)}, .spring = {.frequency = options.hertz, .damping = options.dampingRatio}};
        joint = world.addJoint(Joint2D::Type::Target, body, std::nullopt, pull);
        held = body;
        target = hold;
        handle = simulation.toLocalPoint(body.getId(), hold);
        held.setAwake(true);
        return held;
    }

    return std::nullopt;
}

void Grabber2D::moveTo(math::Vec2 value) {
    target = ValueValidator2D::checkFinite(value, "A grabber needs a finite target.");

    if (isHolding()) {
        joint.setTarget(value);
    }
}

void Grabber2D::release() {
    joint.destroy();
    joint = {};
    held = {};
}

bool Grabber2D::isHolding() const {
    return joint.isValid();
}

std::optional<Body2D> Grabber2D::getBody() const {
    return isHolding() ? std::optional(held) : std::nullopt;
}

math::Vec2 Grabber2D::getHandle() const {
    if (!isHolding()) {
        return target;
    }

    return world.getSimulation().toWorldPoint(held.getId(), handle);
}

float Grabber2D::getForce() const {
    return isHolding() ? joint.getMotor().maxForce : 0.0F;
}

} // namespace haylen::physics2d
