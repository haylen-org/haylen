#include "3d/physics/PortableState3D.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <unordered_map>

#include "3d/physics/JointValidator3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/AngleLimit.hpp"

namespace haylen::physics3d {

void PortableState3D::save(const PhysicsWorld3D& world, std::vector<std::byte>& bytes) {
    const Parts parts = collect(world.getSimulation());
    write(capture(world, parts), bytes);
}

void PortableState3D::restore(PhysicsWorld3D& world, std::span<const std::byte> bytes) {
    Contents contents = read(bytes);
    moveTo(world.getOrigin(), contents);
    const Parts parts = collect(world.getSimulation());
    check(world, parts, contents);
    apply(world, parts, contents);
}

// The places of the bodies in the state stand around the origin of the world that wrote it, such as the one of a server that follows another player.
void PortableState3D::moveTo(math::DVec3 origin, Contents& contents) {
    if (contents.origin == origin) {
        return;
    }

    for (BodyEntry& body : contents.bodies) {
        body.transform.position = (contents.origin + math::DVec3::fromVec3(body.transform.position) - origin).toVec3();
        if (!body.transform.position.isFinite()) {
            throw PortableStateError3D(PortableStateError3D::Problem::Value);
        }
    }

    contents.origin = origin;
}

// Characters and vehicles own the bodies they made or took, so only the bodies of the app and the joints that hold them alone belong to the state.
PortableState3D::Parts PortableState3D::collect(const Simulation3D& simulation) {
    Parts parts;
    std::vector<Simulation3D::BodyId> bodyIds;
    simulation.collectBodies(bodyIds);
    std::unordered_map<Simulation3D::BodyId, std::uint32_t> places;
    for (const Simulation3D::BodyId id : bodyIds) {
        if (simulation.getBodyOwner(id) == Simulation3D::BodyOwner::World) {
            places.emplace(id, static_cast<std::uint32_t>(parts.bodies.size()));
            parts.bodies.push_back(id);
        }
    }

    std::vector<Simulation3D::JointId> jointIds;
    simulation.collectJoints(jointIds);
    for (const Simulation3D::JointId id : jointIds) {
        const auto [first, second] = simulation.getJointBodies(id);
        const auto firstPlace = places.find(first);
        const auto secondPlace = second ? places.find(*second) : places.end();
        if (firstPlace == places.end() || (second && secondPlace == places.end())) {
            continue;
        }

        parts.joints.push_back({.id = id, .first = firstPlace->second, .second = second ? std::optional(secondPlace->second) : std::nullopt});
    }

    return parts;
}

PortableState3D::Contents PortableState3D::capture(const PhysicsWorld3D& world, const Parts& parts) {
    const Simulation3D& simulation = world.getSimulation();
    Contents contents;
    contents.gravity = world.getGravity();
    contents.origin = world.getOrigin();
    contents.bodies.reserve(parts.bodies.size());
    for (const Simulation3D::BodyId id : parts.bodies) {
        contents.bodies.push_back(captureBody(simulation, id));
    }

    contents.joints.reserve(parts.joints.size());
    for (const JointPlace& place : parts.joints) {
        contents.joints.push_back(captureJoint(world, simulation, place));
    }

    return contents;
}

// The mass, the inertia and the center of mass move only a dynamic body, so the state holds them for dynamic bodies alone.
PortableState3D::BodyEntry PortableState3D::captureBody(const Simulation3D& simulation, Simulation3D::BodyId id) {
    BodyEntry body;
    body.type = simulation.getBodyType(id);
    body.motionQuality = simulation.getMotionQuality(id);
    body.locks = simulation.getMotionLocks(id);
    body.shape = simulation.getBodyShape(id)->getKind();
    body.frictionCombine = simulation.getCombineRule(id, Body3D::Material::Friction);
    body.restitutionCombine = simulation.getCombineRule(id, Body3D::Material::Restitution);
    body.sleepEnabled = simulation.hasBodyFlag(id, Body3D::Flag::SleepEnabled);
    body.awake = simulation.hasBodyFlag(id, Body3D::Flag::Awake);
    body.sensor = simulation.hasBodyFlag(id, Body3D::Flag::Sensor);
    body.collideWithStatic = simulation.hasBodyFlag(id, Body3D::Flag::CollideWithStatic);
    body.enhancedInternalEdgeRemoval = simulation.hasBodyFlag(id, Body3D::Flag::EnhancedInternalEdgeRemoval);
    body.enabled = simulation.hasBodyFlag(id, Body3D::Flag::Enabled);
    body.events = simulation.getBodyEvents(id);
    body.filter = simulation.getBodyFilter(id);
    body.transform = simulation.getBodyTransform(id);
    if (body.type != Body3D::Type::Static) {
        body.linearVelocity = simulation.getBodyVector(id, Body3D::Vector::LinearVelocity);
        body.angularVelocity = simulation.getBodyVector(id, Body3D::Vector::AngularVelocity);
    }

    if (body.type == Body3D::Type::Dynamic) {
        body.mass = simulation.getBodyValue(id, Body3D::Value::Mass);
        body.inertia = simulation.getBodyVector(id, Body3D::Vector::Inertia);
        body.centerOfMass = simulation.getBodyVector(id, Body3D::Vector::CenterOfMass);
    }

    body.linearDamping = simulation.getBodyValue(id, Body3D::Value::LinearDamping);
    body.angularDamping = simulation.getBodyValue(id, Body3D::Value::AngularDamping);
    body.gravityScale = simulation.getBodyValue(id, Body3D::Value::GravityScale);
    body.maxLinearSpeed = simulation.getBodyValue(id, Body3D::Value::MaxLinearSpeed);
    body.maxAngularSpeed = simulation.getBodyValue(id, Body3D::Value::MaxAngularSpeed);
    body.friction = simulation.getBodyValue(id, Body3D::Value::Friction);
    body.restitution = simulation.getBodyValue(id, Body3D::Value::Restitution);
    return body;
}

PortableState3D::JointEntry PortableState3D::captureJoint(const PhysicsWorld3D& world, const Simulation3D& simulation, const JointPlace& place) {
    JointEntry joint;
    joint.type = simulation.getJointType(place.id);
    joint.first = place.first;
    joint.second = place.second;
    joint.enabled = simulation.isJointEnabled(place.id);
    joint.priority = simulation.getJointPriority(place.id);
    const PhysicsWorld3D::BreakLimits limits = world.getBreakLimits(place.id);
    joint.breakForce = limits.force;
    joint.breakTorque = limits.torque;
    if (hasLimits(joint.type)) {
        joint.lower = simulation.getJointValue(place.id, Joint3D::Value::Lower);
        joint.upper = simulation.getJointValue(place.id, Joint3D::Value::Upper);
    }

    if (hasLimitSpring(joint.type)) {
        joint.limitSpring = simulation.getLimitSpring(place.id);
    }

    if (hasFriction(joint.type)) {
        joint.friction = simulation.getJointValue(place.id, Joint3D::Value::Friction);
    }

    if (hasCone(joint.type)) {
        joint.halfConeAngle = simulation.getJointValue(place.id, Joint3D::Value::HalfConeAngle);
    }

    if (hasMotor(joint.type)) {
        joint.motor = simulation.getJointMotor(place.id, Joint3D::MotorSlot::Main);
    }

    if (joint.type == Joint3D::Type::SwingTwist) {
        joint.planeHalfConeAngle = simulation.getJointValue(place.id, Joint3D::Value::PlaneHalfConeAngle);
        joint.swingMotor = simulation.getJointMotor(place.id, Joint3D::MotorSlot::Swing);
        joint.targetAngularVelocity = simulation.getTargetAngularVelocity(place.id);
    }

    if (joint.type == Joint3D::Type::SwingTwist || joint.type == Joint3D::Type::SixDof) {
        joint.targetRotation = simulation.getTargetRotation(place.id);
    }

    if (joint.type == Joint3D::Type::SixDof) {
        for (std::size_t axis = 0; axis < joint.axes.size(); ++axis) {
            joint.axes[axis] = simulation.getJointAxis(place.id, static_cast<Joint3D::Axis>(axis));
        }
    }

    return joint;
}

void PortableState3D::write(const Contents& contents, std::vector<std::byte>& bytes) {
    bytes.clear();
    bytes.insert(bytes.end(), kSignature.begin(), kSignature.end());
    Writer writer(bytes);
    writer.writeUnsigned(kVersion);
    writer.writeVector(contents.gravity);
    writer.writePlace(contents.origin);
    writer.writeUnsigned(static_cast<std::uint32_t>(contents.bodies.size()));
    writer.writeUnsigned(static_cast<std::uint32_t>(contents.joints.size()));
    for (const BodyEntry& body : contents.bodies) {
        writeBody(writer, body);
    }

    for (const JointEntry& joint : contents.joints) {
        writeJoint(writer, joint);
    }
}

void PortableState3D::writeBody(Writer& writer, const BodyEntry& body) {
    const Body3D::MotionLocks& locks = body.locks;
    const std::uint8_t lockBits = (locks.x ? 1U : 0U) | (locks.y ? 2U : 0U) | (locks.z ? 4U : 0U) | (locks.rotationX ? 8U : 0U) | (locks.rotationY ? 16U : 0U) | (locks.rotationZ ? 32U : 0U);
    const std::uint8_t switches = (body.sleepEnabled ? kSleepEnabled : 0U) | (body.awake ? kAwake : 0U) | (body.sensor ? kSensor : 0U) | (body.collideWithStatic ? kCollideWithStatic : 0U) | (body.enhancedInternalEdgeRemoval ? kEdgeRemoval : 0U) | (body.enabled ? kEnabled : 0U);
    const Body3D::Events& events = body.events;
    const std::uint8_t eventBits = (events.contact ? 1U : 0U) | (events.persist ? 2U : 0U) | (events.hit ? 4U : 0U) | (events.sensor ? 8U : 0U) | (events.sleep ? 16U : 0U);
    writer.writeByte(static_cast<std::uint8_t>(body.type));
    writer.writeByte(static_cast<std::uint8_t>(body.motionQuality));
    writer.writeByte(lockBits);
    writer.writeByte(switches);
    writer.writeByte(eventBits);
    writer.writeByte(static_cast<std::uint8_t>(body.frictionCombine));
    writer.writeByte(static_cast<std::uint8_t>(body.restitutionCombine));
    writer.writeByte(static_cast<std::uint8_t>(body.shape));

    writer.writeUnsigned(body.filter.category);
    writer.writeUnsigned(body.filter.mask);
    writer.writeUnsigned(std::bit_cast<std::uint32_t>(body.filter.group));
    writer.writeVector(body.transform.position);
    writer.writeRotation(body.transform.rotation);
    writer.writeVector(body.linearVelocity);
    writer.writeVector(body.angularVelocity);
    writer.writeFloat(body.mass);
    writer.writeVector(body.inertia);
    writer.writeVector(body.centerOfMass);
    writer.writeFloat(body.linearDamping);
    writer.writeFloat(body.angularDamping);
    writer.writeFloat(body.gravityScale);
    writer.writeFloat(body.maxLinearSpeed);
    writer.writeFloat(body.maxAngularSpeed);
    writer.writeFloat(body.friction);
    writer.writeFloat(body.restitution);
}

void PortableState3D::writeJoint(Writer& writer, const JointEntry& joint) {
    const std::uint8_t switches = (joint.enabled ? kJointEnabled : 0U) | (joint.second ? kJointSecond : 0U) | (joint.breakForce ? kJointBreakForce : 0U) | (joint.breakTorque ? kJointBreakTorque : 0U);
    writer.writeByte(static_cast<std::uint8_t>(joint.type));
    writer.writeByte(switches);
    writer.writeUnsigned(joint.first);
    writer.writeUnsigned(joint.second.value_or(0));
    writer.writeUnsigned(std::bit_cast<std::uint32_t>(joint.priority));
    writer.writeFloat(joint.breakForce.value_or(0.0F));
    writer.writeFloat(joint.breakTorque.value_or(0.0F));

    if (hasLimits(joint.type)) {
        writer.writeFloat(joint.lower);
        writer.writeFloat(joint.upper);
    }

    if (hasLimitSpring(joint.type)) {
        writer.writeSpring(joint.limitSpring);
    }

    if (hasFriction(joint.type)) {
        writer.writeFloat(joint.friction);
    }

    if (hasCone(joint.type)) {
        writer.writeFloat(joint.halfConeAngle);
    }

    if (hasMotor(joint.type)) {
        writer.writeMotor(joint.motor);
    }

    if (joint.type == Joint3D::Type::SwingTwist) {
        writer.writeFloat(joint.planeHalfConeAngle);
        writer.writeMotor(joint.swingMotor);
        writer.writeVector(joint.targetAngularVelocity);
    }

    if (joint.type == Joint3D::Type::SwingTwist || joint.type == Joint3D::Type::SixDof) {
        writer.writeRotation(joint.targetRotation);
    }

    if (joint.type == Joint3D::Type::SixDof) {
        for (const Joint3D::AxisSettings& axis : joint.axes) {
            writer.writeByte(static_cast<std::uint8_t>(axis.mode));
            writer.writeFloat(axis.lower);
            writer.writeFloat(axis.upper);
            writer.writeSpring(axis.limitSpring);
            writer.writeFloat(axis.friction);
            writer.writeMotor(axis.motor);
        }
    }
}

// The counts must fit the bytes that follow them before any list takes room for them, so a count that a damaged state names never reserves memory beyond its own size.
PortableState3D::Contents PortableState3D::read(std::span<const std::byte> bytes) {
    if (bytes.size() < kSignature.size() || !std::ranges::equal(bytes.first(kSignature.size()), kSignature)) {
        throw PortableStateError3D(PortableStateError3D::Problem::Structure);
    }

    Reader reader(bytes.subspan(kSignature.size()));
    if (reader.readUnsigned() != kVersion) {
        throw PortableStateError3D(PortableStateError3D::Problem::Version);
    }

    Contents contents;
    contents.gravity = reader.readVector();
    contents.origin = reader.readPlace();
    const std::size_t bodyCount = reader.readUnsigned();
    const std::size_t jointCount = reader.readUnsigned();
    if (bodyCount > reader.getRemaining() / kBodyBytes || jointCount > (reader.getRemaining() - bodyCount * kBodyBytes) / kJointBytes) {
        throw PortableStateError3D(PortableStateError3D::Problem::Structure);
    }

    contents.bodies.reserve(bodyCount);
    for (std::size_t index = 0; index < bodyCount; ++index) {
        contents.bodies.push_back(readBody(reader));
    }

    contents.joints.reserve(jointCount);
    for (std::size_t index = 0; index < jointCount; ++index) {
        contents.joints.push_back(readJoint(reader, bodyCount));
    }

    if (reader.getRemaining() != 0) {
        throw PortableStateError3D(PortableStateError3D::Problem::Structure);
    }

    return contents;
}

PortableState3D::BodyEntry PortableState3D::readBody(Reader& reader) {
    BodyEntry body;
    body.type = static_cast<Body3D::Type>(reader.readEnum(3));
    body.motionQuality = static_cast<Body3D::MotionQuality>(reader.readEnum(2));
    const std::uint8_t lockBits = reader.readSwitches(kLockSwitches);
    const std::uint8_t switches = reader.readSwitches(kBodySwitches);
    const std::uint8_t eventBits = reader.readSwitches(kEventSwitches);
    body.frictionCombine = static_cast<Body3D::CombineRule>(reader.readEnum(4));
    body.restitutionCombine = static_cast<Body3D::CombineRule>(reader.readEnum(4));
    body.shape = static_cast<CollisionShape3D::Kind>(reader.readEnum(static_cast<std::uint8_t>(core::EnumNames<CollisionShape3D::Kind>::kNames.size())));
    body.locks = {.x = (lockBits & 1U) != 0, .y = (lockBits & 2U) != 0, .z = (lockBits & 4U) != 0, .rotationX = (lockBits & 8U) != 0, .rotationY = (lockBits & 16U) != 0, .rotationZ = (lockBits & 32U) != 0};
    body.sleepEnabled = (switches & kSleepEnabled) != 0;
    body.awake = (switches & kAwake) != 0;
    body.sensor = (switches & kSensor) != 0;
    body.collideWithStatic = (switches & kCollideWithStatic) != 0;
    body.enhancedInternalEdgeRemoval = (switches & kEdgeRemoval) != 0;
    body.enabled = (switches & kEnabled) != 0;
    body.events = {.contact = (eventBits & 1U) != 0, .persist = (eventBits & 2U) != 0, .hit = (eventBits & 4U) != 0, .sensor = (eventBits & 8U) != 0, .sleep = (eventBits & 16U) != 0};

    body.filter.category = reader.readUnsigned();
    body.filter.mask = reader.readUnsigned();
    body.filter.group = std::bit_cast<int>(reader.readUnsigned());
    body.transform.position = reader.readVector();
    body.transform.rotation = reader.readRotation();
    body.linearVelocity = reader.readVector();
    body.angularVelocity = reader.readVector();
    body.mass = reader.readFloat();
    body.inertia = reader.readVector();
    body.centerOfMass = reader.readVector();
    body.linearDamping = reader.readFloat();
    body.angularDamping = reader.readFloat();
    body.gravityScale = reader.readFloat();
    body.maxLinearSpeed = reader.readFloat();
    body.maxAngularSpeed = reader.readFloat();
    body.friction = reader.readFloat();
    body.restitution = reader.readFloat();
    return body;
}

PortableState3D::JointEntry PortableState3D::readJoint(Reader& reader, std::size_t bodyCount) {
    JointEntry joint;
    joint.type = static_cast<Joint3D::Type>(reader.readEnum(static_cast<std::uint8_t>(core::EnumNames<Joint3D::Type>::kNames.size())));
    const std::uint8_t switches = reader.readSwitches(kJointSwitches);
    joint.enabled = (switches & kJointEnabled) != 0;
    joint.first = reader.readUnsigned();
    const std::uint32_t second = reader.readUnsigned();
    const bool hasSecond = (switches & kJointSecond) != 0;
    if (joint.first >= bodyCount || (hasSecond && (second >= bodyCount || second == joint.first)) || (!hasSecond && second != 0)) {
        throw PortableStateError3D(PortableStateError3D::Problem::Value);
    }

    joint.second = hasSecond ? std::optional(second) : std::nullopt;
    joint.priority = std::bit_cast<int>(reader.readUnsigned());
    const float breakForce = reader.readFloat();
    const float breakTorque = reader.readFloat();
    joint.breakForce = (switches & kJointBreakForce) != 0 ? std::optional(breakForce) : std::nullopt;
    joint.breakTorque = (switches & kJointBreakTorque) != 0 ? std::optional(breakTorque) : std::nullopt;

    if (hasLimits(joint.type)) {
        joint.lower = reader.readFloat();
        joint.upper = reader.readFloat();
    }

    if (hasLimitSpring(joint.type)) {
        joint.limitSpring = reader.readSpring();
    }

    if (hasFriction(joint.type)) {
        joint.friction = reader.readFloat();
    }

    if (hasCone(joint.type)) {
        joint.halfConeAngle = reader.readFloat();
    }

    if (hasMotor(joint.type)) {
        joint.motor = reader.readMotor();
    }

    if (joint.type == Joint3D::Type::SwingTwist) {
        joint.planeHalfConeAngle = reader.readFloat();
        joint.swingMotor = reader.readMotor();
        joint.targetAngularVelocity = reader.readVector();
    }

    if (joint.type == Joint3D::Type::SwingTwist || joint.type == Joint3D::Type::SixDof) {
        joint.targetRotation = reader.readRotation();
    }

    if (joint.type == Joint3D::Type::SixDof) {
        for (Joint3D::AxisSettings& axis : joint.axes) {
            axis.mode = static_cast<Joint3D::AxisMode>(reader.readEnum(3));
            axis.lower = reader.readFloat();
            axis.upper = reader.readFloat();
            axis.limitSpring = reader.readSpring();
            axis.friction = reader.readFloat();
            axis.motor = reader.readMotor();
        }
    }

    return joint;
}

void PortableState3D::check(const PhysicsWorld3D& world, const Parts& parts, const Contents& contents) {
    if (contents.bodies.size() != parts.bodies.size() || contents.joints.size() != parts.joints.size()) {
        throw PortableStateError3D(PortableStateError3D::Problem::World);
    }

    const Simulation3D& simulation = world.getSimulation();
    for (std::size_t index = 0; index < parts.joints.size(); ++index) {
        const JointPlace& place = parts.joints[index];
        const JointEntry& joint = contents.joints[index];
        if (simulation.getJointType(place.id) != joint.type || place.first != joint.first || place.second != joint.second) {
            throw PortableStateError3D(PortableStateError3D::Problem::World);
        }
    }

    for (std::size_t index = 0; index < parts.bodies.size(); ++index) {
        checkBody(world, parts.bodies[index], contents.bodies[index]);
    }

    for (const JointEntry& joint : contents.joints) {
        checkJoint(joint);
    }

    if (!std::isfinite(contents.gravity.x) || !std::isfinite(contents.gravity.y) || !std::isfinite(contents.gravity.z)) {
        throw PortableStateError3D(PortableStateError3D::Problem::Value);
    }
}

// A body keeps its shape, so a state that gives it another kind of shape, or makes it dynamic around a shape without a volume, belongs to another world. Every other value goes through the checks of the options of a body, with velocities that only their finite values bound, since the physics holds each velocity within the max speed of its body itself.
void PortableState3D::checkBody(const PhysicsWorld3D& world, Simulation3D::BodyId id, const BodyEntry& body) {
    const std::shared_ptr<const CollisionShape3D> shape = world.getSimulation().getBodyShape(id);
    if (shape->getKind() != body.shape || (body.type == Body3D::Type::Dynamic && !shape->isSolid())) {
        throw PortableStateError3D(PortableStateError3D::Problem::World);
    }

    const bool dynamic = body.type == Body3D::Type::Dynamic;
    const bool still = body.linearVelocity.isZero() && body.angularVelocity.isZero();
    const bool weightless = body.mass == 0.0F && body.inertia.isZero() && body.centerOfMass.isZero();
    const bool finite = std::isfinite(body.linearVelocity.getLength()) && std::isfinite(body.angularVelocity.getLength());
    if (!finite || (body.type == Body3D::Type::Static && !still) || (!dynamic && !weightless)) {
        throw PortableStateError3D(PortableStateError3D::Problem::Value);
    }

    const Body3D::Options options{
        .type = body.type,
        .shape = shape,
        .position = body.transform.position,
        .rotation = body.transform.rotation,
        .motionQuality = body.motionQuality,
        .locks = body.locks,
        .mass = dynamic ? std::optional(body.mass) : std::nullopt,
        .inertia = dynamic ? std::optional(body.inertia) : std::nullopt,
        .centerOfMass = dynamic ? std::optional(body.centerOfMass) : std::nullopt,
        .linearDamping = body.linearDamping,
        .angularDamping = body.angularDamping,
        .gravityScale = body.gravityScale,
        .maxLinearSpeed = body.maxLinearSpeed,
        .maxAngularSpeed = body.maxAngularSpeed,
        .friction = body.friction,
        .restitution = body.restitution,
    };
    try {
        options.validate(world.getBackendName());
    } catch (const std::invalid_argument&) {
        throw PortableStateError3D(PortableStateError3D::Problem::Value);
    }
}

void PortableState3D::checkJoint(const JointEntry& joint) {
    try {
        JointValidator3D::requirePriority(joint.priority);
        JointValidator3D::requireBreakLimit(joint.breakForce);
        JointValidator3D::requireBreakLimit(joint.breakTorque);
        if (hasLimits(joint.type)) {
            JointValidator3D::requireLimits(joint.type, joint.lower, joint.upper);
        }

        JointValidator3D::requireSpring(joint.limitSpring);
        JointValidator3D::requireNonNegative("friction", joint.friction);
        JointValidator3D::requireConeAngle(joint.halfConeAngle);
        JointValidator3D::requireConeAngle(joint.planeHalfConeAngle);
        JointValidator3D::requireMotor(joint.type, joint.motor);
        JointValidator3D::requireMotor(joint.type, joint.swingMotor);
        JointValidator3D::requireRotation("target rotation", joint.targetRotation);
        JointValidator3D::requireFinite("target angular velocity", joint.targetAngularVelocity);
        for (std::size_t axis = 0; axis < joint.axes.size(); ++axis) {
            JointValidator3D::requireAxis(static_cast<Joint3D::Axis>(axis), joint.axes[axis]);
        }
    } catch (const std::invalid_argument&) {
        throw PortableStateError3D(PortableStateError3D::Problem::Value);
    }
}

// The values of a joint wake the bodies that it holds, so the sleep of the bodies comes after every joint.
void PortableState3D::apply(PhysicsWorld3D& world, const Parts& parts, const Contents& contents) {
    world.setGravity(contents.gravity);
    for (std::size_t index = 0; index < parts.bodies.size(); ++index) {
        applyBody(world, parts.bodies[index], contents.bodies[index]);
    }

    for (std::size_t index = 0; index < parts.joints.size(); ++index) {
        applyJoint(world, parts.joints[index].id, contents.joints[index]);
    }

    for (std::size_t index = 0; index < parts.bodies.size(); ++index) {
        world.changeSimulation().setBodyFlag(parts.bodies[index], Body3D::Flag::Awake, contents.bodies[index].awake);
    }
}

// A dynamic body takes new locks before its type, and any other body after, so a body never stands dynamic without a free axis. Writing a mass, an inertia or a center of mass marks it as set by the app, so only one that differs from what the body has is written.
void PortableState3D::applyBody(PhysicsWorld3D& world, Simulation3D::BodyId id, const BodyEntry& body) {
    Simulation3D& simulation = world.changeSimulation();
    const bool dynamic = body.type == Body3D::Type::Dynamic;
    const bool relock = simulation.getMotionLocks(id) != body.locks;
    if (dynamic && relock) {
        simulation.setMotionLocks(id, body.locks);
    }

    if (simulation.getBodyType(id) != body.type) {
        simulation.setBodyType(id, body.type);
    }

    if (!dynamic && relock) {
        simulation.setMotionLocks(id, body.locks);
    }

    simulation.setMotionQuality(id, body.motionQuality);
    simulation.setBodyTransform(id, {.position = body.transform.position, .rotation = body.transform.rotation.getNormalized()});
    world.forgetMotion(id);

    simulation.setCombineRule(id, Body3D::Material::Friction, body.frictionCombine);
    simulation.setCombineRule(id, Body3D::Material::Restitution, body.restitutionCombine);
    simulation.setBodyFlag(id, Body3D::Flag::SleepEnabled, body.sleepEnabled);
    simulation.setBodyFlag(id, Body3D::Flag::Sensor, body.sensor);
    simulation.setBodyFlag(id, Body3D::Flag::CollideWithStatic, body.collideWithStatic);
    simulation.setBodyFlag(id, Body3D::Flag::EnhancedInternalEdgeRemoval, body.enhancedInternalEdgeRemoval);
    simulation.setBodyEvents(id, body.events);
    simulation.setBodyFilter(id, body.filter);
    simulation.setBodyValue(id, Body3D::Value::LinearDamping, body.linearDamping);
    simulation.setBodyValue(id, Body3D::Value::AngularDamping, body.angularDamping);
    simulation.setBodyValue(id, Body3D::Value::GravityScale, body.gravityScale);
    simulation.setBodyValue(id, Body3D::Value::MaxLinearSpeed, body.maxLinearSpeed);
    simulation.setBodyValue(id, Body3D::Value::MaxAngularSpeed, body.maxAngularSpeed);
    simulation.setBodyValue(id, Body3D::Value::Friction, body.friction);
    simulation.setBodyValue(id, Body3D::Value::Restitution, body.restitution);

    if (dynamic && simulation.getBodyValue(id, Body3D::Value::Mass) != body.mass) {
        simulation.setBodyValue(id, Body3D::Value::Mass, body.mass);
    }

    if (dynamic && simulation.getBodyVector(id, Body3D::Vector::Inertia) != body.inertia) {
        simulation.setBodyVector(id, Body3D::Vector::Inertia, body.inertia);
    }

    if (dynamic && simulation.getBodyVector(id, Body3D::Vector::CenterOfMass) != body.centerOfMass) {
        simulation.setBodyVector(id, Body3D::Vector::CenterOfMass, body.centerOfMass);
    }

    if (body.type != Body3D::Type::Static) {
        simulation.setBodyVector(id, Body3D::Vector::LinearVelocity, body.linearVelocity);
        simulation.setBodyVector(id, Body3D::Vector::AngularVelocity, body.angularVelocity);
    }

    simulation.setBodyFlag(id, Body3D::Flag::Enabled, body.enabled);
}

void PortableState3D::applyJoint(PhysicsWorld3D& world, Simulation3D::JointId id, const JointEntry& joint) {
    Simulation3D& simulation = world.changeSimulation();
    simulation.setJointEnabled(id, joint.enabled);
    simulation.setJointPriority(id, joint.priority);
    world.setBreakLimits(id, {.force = joint.breakForce, .torque = joint.breakTorque});
    if (hasLimits(joint.type)) {
        simulation.setJointLimits(id, JointValidator3D::toExactLimit(joint.type, joint.lower), JointValidator3D::toExactLimit(joint.type, joint.upper));
    }

    if (hasLimitSpring(joint.type)) {
        simulation.setLimitSpring(id, joint.limitSpring);
    }

    if (hasFriction(joint.type)) {
        simulation.setJointValue(id, Joint3D::Value::Friction, joint.friction);
    }

    if (hasCone(joint.type)) {
        simulation.setJointValue(id, Joint3D::Value::HalfConeAngle, math::AngleLimit::halfTurn().toExact(joint.halfConeAngle));
    }

    if (hasMotor(joint.type)) {
        simulation.setJointMotor(id, Joint3D::MotorSlot::Main, joint.motor);
    }

    if (joint.type == Joint3D::Type::SwingTwist) {
        simulation.setJointValue(id, Joint3D::Value::PlaneHalfConeAngle, math::AngleLimit::halfTurn().toExact(joint.planeHalfConeAngle));
        simulation.setJointMotor(id, Joint3D::MotorSlot::Swing, joint.swingMotor);
        simulation.setTargetAngularVelocity(id, joint.targetAngularVelocity);
    }

    if (joint.type == Joint3D::Type::SwingTwist || joint.type == Joint3D::Type::SixDof) {
        simulation.setTargetRotation(id, joint.targetRotation.getNormalized());
    }

    if (joint.type == Joint3D::Type::SixDof) {
        for (std::size_t axis = 0; axis < joint.axes.size(); ++axis) {
            const auto each = static_cast<Joint3D::Axis>(axis);
            simulation.setJointAxis(id, each, JointValidator3D::toExact(each, joint.axes[axis]));
        }
    }
}

bool PortableState3D::hasLimits(Joint3D::Type type) noexcept {
    return type == Joint3D::Type::Hinge || type == Joint3D::Type::Slider || type == Joint3D::Type::Distance || type == Joint3D::Type::SwingTwist || type == Joint3D::Type::Pulley;
}

bool PortableState3D::hasLimitSpring(Joint3D::Type type) noexcept {
    return type == Joint3D::Type::Hinge || type == Joint3D::Type::Slider || type == Joint3D::Type::Distance;
}

bool PortableState3D::hasFriction(Joint3D::Type type) noexcept {
    return type == Joint3D::Type::Hinge || type == Joint3D::Type::Slider || type == Joint3D::Type::SwingTwist || type == Joint3D::Type::Path;
}

bool PortableState3D::hasCone(Joint3D::Type type) noexcept {
    return type == Joint3D::Type::Cone || type == Joint3D::Type::SwingTwist;
}

bool PortableState3D::hasMotor(Joint3D::Type type) noexcept {
    return type == Joint3D::Type::Hinge || type == Joint3D::Type::Slider || type == Joint3D::Type::Path || type == Joint3D::Type::SwingTwist;
}

void PortableState3D::Writer::writeByte(std::uint8_t value) {
    bytes.push_back(static_cast<std::byte>(value));
}

void PortableState3D::Writer::writeUnsigned(std::uint32_t value) {
    for (std::uint32_t shift = 0; shift < 32; shift += 8) {
        bytes.push_back(static_cast<std::byte>((value >> shift) & 0xFFU));
    }
}

void PortableState3D::Writer::writeFloat(float value) {
    writeUnsigned(std::bit_cast<std::uint32_t>(value));
}

void PortableState3D::Writer::writeVector(math::Vec3 value) {
    writeFloat(value.x);
    writeFloat(value.y);
    writeFloat(value.z);
}

void PortableState3D::Writer::writePlace(math::DVec3 value) {
    for (const double number : {value.x, value.y, value.z}) {
        const auto bits = std::bit_cast<std::uint64_t>(number);
        writeUnsigned(static_cast<std::uint32_t>(bits & 0xFFFFFFFFU));
        writeUnsigned(static_cast<std::uint32_t>(bits >> 32U));
    }
}

void PortableState3D::Writer::writeRotation(const math::Quat& value) {
    writeFloat(value.x);
    writeFloat(value.y);
    writeFloat(value.z);
    writeFloat(value.w);
}

void PortableState3D::Writer::writeSpring(const Joint3D::Spring& value) {
    writeByte(static_cast<std::uint8_t>(value.mode));
    writeFloat(value.frequency);
    writeFloat(value.stiffness);
    writeFloat(value.damping);
}

void PortableState3D::Writer::writeMotor(const Joint3D::Motor& value) {
    writeByte(static_cast<std::uint8_t>(value.state));
    writeFloat(value.targetVelocity);
    writeFloat(value.targetPosition);
    writeFloat(value.maxForce);
    writeFloat(value.maxTorque);
    writeSpring(value.spring);
}

std::uint8_t PortableState3D::Reader::readByte() {
    if (getRemaining() < 1) {
        throw PortableStateError3D(PortableStateError3D::Problem::Structure);
    }

    return std::to_integer<std::uint8_t>(bytes[offset++]);
}

std::uint32_t PortableState3D::Reader::readUnsigned() {
    if (getRemaining() < 4) {
        throw PortableStateError3D(PortableStateError3D::Problem::Structure);
    }

    std::uint32_t value = 0;
    for (std::uint32_t shift = 0; shift < 32; shift += 8) {
        value |= std::to_integer<std::uint32_t>(bytes[offset++]) << shift;
    }

    return value;
}

float PortableState3D::Reader::readFloat() {
    const float value = std::bit_cast<float>(readUnsigned());
    if (std::isnan(value)) {
        throw PortableStateError3D(PortableStateError3D::Problem::Value);
    }

    return value;
}

math::Vec3 PortableState3D::Reader::readVector() {
    const float x = readFloat();
    const float y = readFloat();
    const float z = readFloat();
    return {x, y, z};
}

math::DVec3 PortableState3D::Reader::readPlace() {
    std::array<double, 3> numbers{};
    for (double& number : numbers) {
        const std::uint64_t low = readUnsigned();
        const std::uint64_t high = readUnsigned();
        number = std::bit_cast<double>(low | (high << 32U));
    }

    const math::DVec3 place{numbers[0], numbers[1], numbers[2]};
    if (!place.isFinite()) {
        throw PortableStateError3D(PortableStateError3D::Problem::Value);
    }

    return place;
}

math::Quat PortableState3D::Reader::readRotation() {
    const float x = readFloat();
    const float y = readFloat();
    const float z = readFloat();
    const float w = readFloat();
    return {x, y, z, w};
}

Joint3D::Spring PortableState3D::Reader::readSpring() {
    Joint3D::Spring spring;
    spring.mode = static_cast<Joint3D::SpringMode>(readEnum(3));
    spring.frequency = readFloat();
    spring.stiffness = readFloat();
    spring.damping = readFloat();
    return spring;
}

Joint3D::Motor PortableState3D::Reader::readMotor() {
    Joint3D::Motor motor;
    motor.state = static_cast<Joint3D::MotorState>(readEnum(3));
    motor.targetVelocity = readFloat();
    motor.targetPosition = readFloat();
    motor.maxForce = readFloat();
    motor.maxTorque = readFloat();
    motor.spring = readSpring();
    return motor;
}

std::uint8_t PortableState3D::Reader::readEnum(std::uint8_t count) {
    const std::uint8_t value = readByte();
    if (value >= count) {
        throw PortableStateError3D(PortableStateError3D::Problem::Value);
    }

    return value;
}

std::uint8_t PortableState3D::Reader::readSwitches(std::uint8_t mask) {
    const std::uint8_t value = readByte();
    if ((value & ~mask) != 0) {
        throw PortableStateError3D(PortableStateError3D::Problem::Value);
    }

    return value;
}

} // namespace haylen::physics3d
