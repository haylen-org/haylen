#include "haylen/2d/physics/Grabber2D.hpp"

#include <box2d/box2d.h>

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

#include "2d/physics/BodyParts2D.hpp"
#include "2d/physics/Box2DConverter.hpp"
#include "haylen/2d/physics/World2D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::physics2d {

Grabber2D::Grabber2D(World2D& owner, const Options& settings) : world(owner) {
    setPickRadius(settings.pickRadius);
    setStrength(settings.strength);
    setHertz(settings.hertz);
    setDampingRatio(settings.dampingRatio);
    options.mask = settings.mask;
    anchor = world.addBody({.type = Body2D::Type::Static});
}

Grabber2D::~Grabber2D() {
    anchor.destroy();
}

void Grabber2D::setPickRadius(float value) {
    if (!std::isfinite(value) || value < 0.0F) {
        throw std::invalid_argument("A grabber needs a finite pick radius of zero or more.");
    }

    options.pickRadius = value;
}

void Grabber2D::setStrength(float value) {
    options.strength = Box2DConverter::toPositive(value, "A grabber needs a positive strength, stiffness and damping ratio.");
    if (isHolding()) {
        joint.setMaxMotorForce(options.strength * getConnectedMass(held) * math::Math::kStandardGravity * world.getPixelsPerMeter());
    }
}

void Grabber2D::setHertz(float value) {
    options.hertz = Box2DConverter::toPositive(value, "A grabber needs a positive strength, stiffness and damping ratio.");
    if (isHolding()) {
        joint.setHertz(options.hertz);
    }
}

void Grabber2D::setDampingRatio(float value) {
    options.dampingRatio = Box2DConverter::toPositive(value, "A grabber needs a positive strength, stiffness and damping ratio.");
    if (isHolding()) {
        joint.setDampingRatio(options.dampingRatio);
    }
}

float Grabber2D::getConnectedMass(const Body2D& body) const {
    std::vector<b2BodyId> pending{b2LoadBodyId(body.getId())};
    std::vector<std::uint64_t> seen{body.getId()};
    std::vector<b2JointId> joints;
    float mass = 0.0F;
    while (!pending.empty()) {
        const b2BodyId current = pending.back();
        pending.pop_back();
        mass += b2Body_GetMass(current);

        joints.resize(static_cast<std::size_t>(b2Body_GetJointCount(current)));
        b2Body_GetJoints(current, joints.data(), static_cast<int>(joints.size()));

        for (const b2JointId link : joints) {
            const b2BodyId first = b2Joint_GetBodyA(link);
            const b2BodyId other = B2_ID_EQUALS(first, current) ? b2Joint_GetBodyB(link) : first;
            const std::uint64_t id = b2StoreBodyId(other);
            if (b2Body_GetType(other) == b2_dynamicBody && std::ranges::find(seen, id) == seen.end()) {
                seen.push_back(id);
                pending.push_back(other);
            }
        }
    }

    return mass;
}

std::optional<Body2D> Grabber2D::grab(math::Vec2 point) {
    release();

    const float scale = world.getPixelsPerMeter();
    const b2Vec2 location = Box2DConverter::toMeters(point, scale);
    world.pick(point, options.pickRadius, picked, {.mask = options.mask});
    for (const Body2D& body : picked) {
        if (body.getType() != Body2D::Type::Dynamic) {
            continue;
        }

        // A point outside the body takes it by the nearest point of its solid parts, so the pull never jumps.
        std::optional<math::Vec2> grip;
        float nearest = 0.0F;
        for (const b2ShapeId part : BodyParts2D::read(body.getId())) {
            if (b2Shape_IsSensor(part)) {
                continue;
            }

            const bool inside = b2Shape_TestPoint(part, location);
            const b2Vec2 closest = inside ? location : b2Shape_GetClosestPoint(part, location);
            const float distance = b2Distance(closest, location);
            if (!grip || distance < nearest) {
                grip = inside ? point : Box2DConverter::toPixels(closest, scale);
                nearest = distance;
            }
        }

        if (!grip) {
            continue;
        }

        const math::Vec2 hold = *grip;

        const float force = options.strength * getConnectedMass(body) * math::Math::kStandardGravity * scale;
        joint = world.addJoint(Joint2D::Type::Mouse, anchor, body, {.anchorB = hold, .maxMotorForce = force, .hertz = options.hertz, .dampingRatio = options.dampingRatio});
        held = body;
        target = hold;
        const b2Vec2 local = b2Body_GetLocalPoint(b2LoadBodyId(body.getId()), Box2DConverter::toMeters(hold, scale));
        handle = {local.x, local.y};
        held.setAwake(true);
        return held;
    }

    return std::nullopt;
}

void Grabber2D::moveTo(math::Vec2 value) {
    target = value;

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

    return Box2DConverter::toPixels(b2Body_GetWorldPoint(b2LoadBodyId(held.getId()), {handle.x, handle.y}), world.getPixelsPerMeter());
}

float Grabber2D::getForce() const {
    return isHolding() ? joint.getMaxMotorForce() : 0.0F;
}

} // namespace haylen::physics2d
