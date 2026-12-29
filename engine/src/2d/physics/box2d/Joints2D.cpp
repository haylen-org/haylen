#include "2d/physics/box2d/Joints2D.hpp"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <limits>

#include "2d/physics/box2d/Converter2D.hpp"
#include "2d/physics/box2d/Simulation2D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::physics2d::box2d {

float Joints2D::toThreshold(float value, float factor) noexcept {
    return value < FLT_MAX ? std::min(value / factor, FLT_MAX) : FLT_MAX;
}

std::uint64_t Joints2D::add(Simulation2D& simulation, Joint2D::Type type, std::uint64_t first, std::optional<std::uint64_t> second, const Joint2D::Options& options) {
    const float scale = simulation.getScale();
    const b2WorldId world = simulation.getWorld();
    const b2Vec2 point = Converter2D::toMeters(options.point, scale);
    const b2Vec2 secondPoint = Converter2D::toMeters(options.secondPoint.value_or(options.point), scale);

    // A joint to the world turns its body against the ground, and a target joint pulls its first body toward its second point, so both hold their first body as the second Box2D body, whose point goes with it, and their second point on the ground or on the second body.
    const bool reversed = isReversed(type, second.has_value());
    const b2BodyId other = second ? b2LoadBodyId(*second) : simulation.getGround();
    const b2BodyId a = reversed ? other : b2LoadBodyId(first);
    const b2BodyId b = reversed ? b2LoadBodyId(first) : other;
    const b2Vec2 pointA = reversed ? secondPoint : point;
    const b2Vec2 pointB = reversed ? point : secondPoint;
    const Joint2D::Motor& motor = options.motor;
    const bool limited = options.lower.has_value();
    const float lower = options.lower.value_or(0.0F);
    const float upper = options.upper.value_or(0.0F);

    // Both frames sit on their points, turned along the axis in the world, so every joint measures its angle from the pose the bodies have now, and the x axis of the first frame is the slide axis of sliders and wheels.
    const math::Vec2 direction = type == Joint2D::Type::Slider || type == Joint2D::Type::Wheel ? options.axis.getNormalized() : math::Vec2{1.0F, 0.0F};
    const b2Vec2 axis = b2Body_GetLocalVector(a, {direction.x, direction.y});
    b2JointDef base = b2DefaultFilterJointDef().base;
    base.bodyIdA = a;
    base.bodyIdB = b;
    base.localFrameA = {.p = b2Body_GetLocalPoint(a, pointA), .q = {.c = axis.x, .s = axis.y}};
    base.localFrameB = {.p = b2Body_GetLocalPoint(b, pointB), .q = b2InvMulRot(b2Body_GetRotation(b), b2MulRot(b2Body_GetRotation(a), base.localFrameA.q))};
    base.forceThreshold = toThreshold(options.breakForce.value_or(FLT_MAX), scale);
    base.torqueThreshold = toThreshold(options.breakTorque.value_or(FLT_MAX), scale * scale);
    base.collideConnected = options.collideConnected;
    b2JointId joint{};

    switch (type) {
    case Joint2D::Type::Fixed: {
        b2WeldJointDef def = b2DefaultWeldJointDef();
        def.base = base;
        def.linearHertz = options.spring.frequency;
        def.angularHertz = options.spring.frequency;
        def.linearDampingRatio = options.spring.damping;
        def.angularDampingRatio = options.spring.damping;
        joint = b2CreateWeldJoint(world, &def);
        break;
    }
    case Joint2D::Type::Distance: {
        // A distance joint with limits or a motor that drives moves freely unless its spring pulls it toward its rest length.
        b2DistanceJointDef def = b2DefaultDistanceJointDef();
        def.base = base;
        def.length = options.restLength / scale;
        def.enableSpring = limited || motor.state == Joint2D::MotorState::Velocity || options.spring.frequency > 0.0F;
        def.hertz = options.spring.frequency;
        def.dampingRatio = options.spring.damping;
        def.enableLimit = limited;
        def.minLength = std::max(lower / scale, Converter2D::kLinearSlop);
        def.maxLength = std::max(upper / scale, def.minLength);
        def.enableMotor = motor.state == Joint2D::MotorState::Velocity;
        def.motorSpeed = motor.targetVelocity / scale;
        def.maxMotorForce = toBox2D(motor.maxForce, scale);
        joint = b2CreateDistanceJoint(world, &def);
        break;
    }
    case Joint2D::Type::Hinge: {
        b2RevoluteJointDef def = b2DefaultRevoluteJointDef();
        def.base = base;
        def.enableLimit = limited;
        def.lowerAngle = lower;
        def.upperAngle = upper;
        def.enableMotor = motor.state == Joint2D::MotorState::Velocity;
        def.motorSpeed = motor.targetVelocity;
        def.maxMotorTorque = toBox2D(motor.maxTorque, scale * scale);
        def.enableSpring = motor.state == Joint2D::MotorState::Position;
        def.hertz = motor.spring.frequency;
        def.dampingRatio = motor.spring.damping;
        joint = b2CreateRevoluteJoint(world, &def);

        // The definition cuts a target off at half a turn, while a running joint takes the short way to any angle.
        b2RevoluteJoint_SetTargetAngle(joint, motor.targetPosition);
        break;
    }
    case Joint2D::Type::Slider: {
        b2PrismaticJointDef def = b2DefaultPrismaticJointDef();
        def.base = base;
        def.enableLimit = limited;
        def.lowerTranslation = lower / scale;
        def.upperTranslation = upper / scale;
        def.enableMotor = motor.state == Joint2D::MotorState::Velocity;
        def.motorSpeed = motor.targetVelocity / scale;
        def.maxMotorForce = toBox2D(motor.maxForce, scale);
        def.enableSpring = motor.state == Joint2D::MotorState::Position;
        def.hertz = motor.spring.frequency;
        def.dampingRatio = motor.spring.damping;
        def.targetTranslation = motor.targetPosition / scale;
        joint = b2CreatePrismaticJoint(world, &def);
        break;
    }
    case Joint2D::Type::Wheel: {
        b2WheelJointDef def = b2DefaultWheelJointDef();
        def.base = base;
        def.enableSpring = options.spring.frequency > 0.0F;
        def.hertz = options.spring.frequency;
        def.dampingRatio = options.spring.damping;
        def.enableLimit = limited;
        def.lowerTranslation = lower / scale;
        def.upperTranslation = upper / scale;
        def.enableMotor = motor.state == Joint2D::MotorState::Velocity;
        def.motorSpeed = motor.targetVelocity;
        def.maxMotorTorque = toBox2D(motor.maxTorque, scale * scale);
        joint = b2CreateWheelJoint(world, &def);
        break;
    }
    case Joint2D::Type::Target: {
        // A target joint is a motor joint whose spring pulls the held point of its body toward a target that the ground holds, and whose turning friction keeps the body from spinning around the point.
        b2MotorJointDef def = b2DefaultMotorJointDef();
        def.base = base;
        def.base.localFrameA = {.p = b2Body_GetLocalPoint(a, pointA), .q = b2Rot_identity};
        def.base.localFrameB = {.p = b2Body_GetLocalPoint(b, pointB), .q = b2Rot_identity};
        def.linearHertz = options.spring.frequency > 0.0F ? options.spring.frequency : kTargetFrequency;
        def.linearDampingRatio = options.spring.damping > 0.0F ? options.spring.damping : kTargetDamping;
        def.maxSpringForce = motor.maxForce < std::numeric_limits<float>::max() ? motor.maxForce / scale : kTargetAcceleration * b2Body_GetMass(b);
        def.maxVelocityTorque = getTargetTurnFriction(b, def.maxSpringForce);
        joint = b2CreateMotorJoint(world, &def);
        simulation.targetJoints.insert(b2StoreJointId(joint));
        break;
    }
    case Joint2D::Type::Motor: {
        // The spring of a motor joint pulls the origin of the second body toward the offset it has now in the space of the first.
        b2MotorJointDef def = b2DefaultMotorJointDef();
        def.base = base;
        def.base.localFrameA = {.p = b2Body_GetLocalPoint(a, b2Body_GetPosition(b)), .q = b2InvMulRot(b2Body_GetRotation(a), b2Body_GetRotation(b))};
        def.base.localFrameB = b2Transform_identity;
        def.linearHertz = options.spring.frequency > 0.0F ? options.spring.frequency : kMotorFrequency;
        def.angularHertz = def.linearHertz;
        def.linearDampingRatio = options.spring.damping > 0.0F ? options.spring.damping : kMotorDamping;
        def.angularDampingRatio = def.linearDampingRatio;
        def.maxSpringForce = toBox2D(motor.maxForce, scale);
        def.maxSpringTorque = toBox2D(motor.maxTorque, scale * scale);
        joint = b2CreateMotorJoint(world, &def);
        break;
    }
    case Joint2D::Type::Filter: {
        b2FilterJointDef def = b2DefaultFilterJointDef();
        def.base.bodyIdA = a;
        def.base.bodyIdB = b;
        joint = b2CreateFilterJoint(world, &def);
        break;
    }
    }

    const std::uint64_t id = b2StoreJointId(joint);
    if (options.friction > 0.0F) {
        setDrive(simulation, id, readDrive(joint), options.friction / (type == Joint2D::Type::Hinge ? scale * scale : scale));
    }

    return id;
}

Joints2D::Drive Joints2D::readDrive(b2JointId joint) {
    if (b2Joint_GetType(joint) == b2_revoluteJoint) {
        return {.on = b2RevoluteJoint_IsMotorEnabled(joint), .speed = b2RevoluteJoint_GetTargetMotorSpeed(joint), .strength = b2RevoluteJoint_GetMaxMotorTorque(joint)};
    }

    return {.on = b2PrismaticJoint_IsMotorEnabled(joint), .speed = b2PrismaticJoint_GetTargetMotorSpeed(joint), .strength = b2PrismaticJoint_GetMaxMotorForce(joint)};
}

void Joints2D::writeDrive(b2JointId joint, const Drive& drive) {
    if (b2Joint_GetType(joint) == b2_revoluteJoint) {
        b2RevoluteJoint_EnableMotor(joint, drive.on);
        b2RevoluteJoint_SetTargetMotorSpeed(joint, drive.speed);
        b2RevoluteJoint_SetMaxMotorTorque(joint, drive.strength);
        return;
    }

    b2PrismaticJoint_EnableMotor(joint, drive.on);
    b2PrismaticJoint_SetTargetMotorSpeed(joint, drive.speed);
    b2PrismaticJoint_SetMaxMotorForce(joint, drive.strength);
}

Joints2D::Drive Joints2D::getDrive(const Simulation2D& simulation, std::uint64_t id) {
    const Friction* friction = simulation.findFriction(id);
    return friction != nullptr ? Drive{.on = friction->drives != 0U, .speed = friction->speed, .strength = friction->strength} : readDrive(b2LoadJointId(id));
}

float Joints2D::getFriction(const Simulation2D& simulation, std::uint64_t id) noexcept {
    const Friction* friction = simulation.findFriction(id);
    return friction != nullptr ? friction->most : 0.0F;
}

// The motor of Box2D drives at the velocity of the app while its motor does, and holds the joint with the friction otherwise, while the spring of the joint works beside it either way.
void Joints2D::setDrive(Simulation2D& simulation, std::uint64_t id, const Drive& drive, float friction) {
    if (friction <= 0.0F) {
        simulation.forgetFriction(id);
        writeDrive(b2LoadJointId(id), drive);
        return;
    }

    simulation.keepFriction({.joint = id, .most = friction, .speed = drive.speed, .strength = drive.strength, .drives = drive.on ? 1U : 0U});
    writeDrive(b2LoadJointId(id), drive.on ? drive : Drive{.on = true, .strength = friction});
}

// A share of the pull of a target joint at the radius of gyration of its body, the distance at which the mass of the body turns as it does.
float Joints2D::getTargetTurnFriction(b2BodyId body, float force) {
    const b2MassData mass = b2Body_GetMassData(body);
    return mass.mass > 0.0F ? kTargetTurnFriction * std::sqrt(mass.rotationalInertia / mass.mass) * force : 0.0F;
}

float Joints2D::toBox2D(float value, float factor) {
    return value < std::numeric_limits<float>::max() ? value / factor : std::numeric_limits<float>::max();
}

float Joints2D::fromBox2D(float value, float factor) {
    return value < std::numeric_limits<float>::max() ? value * factor : std::numeric_limits<float>::max();
}

bool Joints2D::isReversed(Joint2D::Type type, bool hasSecond) noexcept {
    return !hasSecond || type == Joint2D::Type::Target;
}

bool Joints2D::isReversed(const Simulation2D& simulation, b2JointId joint) {
    return isReversed(getType(simulation, b2StoreJointId(joint)), !B2_ID_EQUALS(b2Joint_GetBodyA(joint), simulation.getGround()));
}

Joint2D::Type Joints2D::getType(const Simulation2D& simulation, std::uint64_t id) {
    switch (b2Joint_GetType(b2LoadJointId(id))) {
    case b2_weldJoint:
        return Joint2D::Type::Fixed;
    case b2_distanceJoint:
        return Joint2D::Type::Distance;
    case b2_revoluteJoint:
        return Joint2D::Type::Hinge;
    case b2_prismaticJoint:
        return Joint2D::Type::Slider;
    case b2_wheelJoint:
        return Joint2D::Type::Wheel;
    case b2_motorJoint:
        return simulation.isTargetJoint(id) ? Joint2D::Type::Target : Joint2D::Type::Motor;
    default:
        return Joint2D::Type::Filter;
    }
}

Joint2D::Load Joints2D::getLoad(b2JointId joint, float scale) {
    return {.force = b2Length(b2Joint_GetConstraintForce(joint)) * scale, .torque = std::abs(b2Joint_GetConstraintTorque(joint)) * scale * scale};
}

// A joint without a break limit holds the largest float as its threshold, and Box2D reports an awake joint whose load reaches its threshold, so a new limit wakes the joint.
float Joints2D::getValue(const Simulation2D& simulation, std::uint64_t id, JointValue which) {
    const b2JointId joint = b2LoadJointId(id);
    const float scale = simulation.getScale();
    const Joint2D::Type type = getType(simulation, id);
    switch (which) {
    case JointValue::LinearSeparation:
        return b2Joint_GetLinearSeparation(joint) * scale;
    case JointValue::AngularSeparation:
        return b2Joint_GetAngularSeparation(joint);
    case JointValue::BreakForce: {
        const float threshold = b2Joint_GetForceThreshold(joint);
        return threshold < FLT_MAX ? threshold * scale : std::numeric_limits<float>::infinity();
    }
    case JointValue::BreakTorque: {
        const float threshold = b2Joint_GetTorqueThreshold(joint);
        return threshold < FLT_MAX ? threshold * scale * scale : std::numeric_limits<float>::infinity();
    }
    case JointValue::Angle:
        return b2RevoluteJoint_GetCurrentAngle(joint);
    case JointValue::Position:
        return b2PrismaticJoint_GetCurrentTranslation(joint) * scale;
    case JointValue::Length:
        return b2DistanceJoint_GetCurrentLength(joint) * scale;
    case JointValue::Lower:
    case JointValue::Upper:
        return getLimit(simulation, joint, which);
    case JointValue::RestLength:
        return b2DistanceJoint_GetRestLength(joint) * scale;
    case JointValue::MotorForce:
        return (type == Joint2D::Type::Slider ? b2PrismaticJoint_GetCurrentMotorForce(joint) : b2DistanceJoint_GetCurrentMotorForce(joint)) * scale;
    case JointValue::MotorTorque:
        return (type == Joint2D::Type::Hinge ? b2RevoluteJoint_GetCurrentMotorTorque(joint) : b2WheelJoint_GetCurrentMotorTorque(joint)) * scale * scale;
    case JointValue::Friction:
        return getFriction(simulation, id) * (type == Joint2D::Type::Hinge ? scale * scale : scale);
    case JointValue::AngularOffset: {
        const b2Rot rotation = b2Joint_GetLocalFrameA(joint).q;
        return math::Math::atan2(rotation.s, rotation.c);
    }
    }

    return 0.0F;
}

void Joints2D::setValue(Simulation2D& simulation, std::uint64_t id, JointValue which, float value) {
    const b2JointId joint = b2LoadJointId(id);
    const float scale = simulation.getScale();
    switch (which) {
    case JointValue::BreakForce:
        b2Joint_SetForceThreshold(joint, toThreshold(value, scale));
        break;
    case JointValue::BreakTorque:
        b2Joint_SetTorqueThreshold(joint, toThreshold(value, scale * scale));
        break;
    case JointValue::RestLength:
        b2DistanceJoint_SetRestLength(joint, value / scale);
        break;
    case JointValue::Friction:
        setDrive(simulation, id, getDrive(simulation, id), value / (getType(simulation, id) == Joint2D::Type::Hinge ? scale * scale : scale));
        break;
    case JointValue::AngularOffset:
        b2Joint_SetLocalFrameA(joint, {.p = b2Joint_GetLocalFrameA(joint).p, .q = {.c = math::Math::cos(value), .s = math::Math::sin(value)}});
        break;
    default:
        break;
    }

    b2Joint_WakeBodies(joint);
}

float Joints2D::getLimit(const Simulation2D& simulation, b2JointId joint, JointValue which) {
    const bool lower = which == JointValue::Lower;
    const float scale = simulation.getScale();
    switch (getType(simulation, b2StoreJointId(joint))) {
    case Joint2D::Type::Hinge:
        return lower ? b2RevoluteJoint_GetLowerLimit(joint) : b2RevoluteJoint_GetUpperLimit(joint);
    case Joint2D::Type::Slider:
        return (lower ? b2PrismaticJoint_GetLowerLimit(joint) : b2PrismaticJoint_GetUpperLimit(joint)) * scale;
    case Joint2D::Type::Wheel:
        return (lower ? b2WheelJoint_GetLowerLimit(joint) : b2WheelJoint_GetUpperLimit(joint)) * scale;
    default:
        return (lower ? b2DistanceJoint_GetLowerLimit(joint) : b2DistanceJoint_GetUpperLimit(joint)) * scale;
    }
}

// A distance joint is free once its limits, its motor or its spring let its length change, which Box2D tells by its spring being on.
void Joints2D::setDistanceSpring(b2JointId joint, float frequency) {
    const bool held = !b2DistanceJoint_IsSpringEnabled(joint) || b2DistanceJoint_GetSpringHertz(joint) > 0.0F;
    const bool free = b2DistanceJoint_IsLimitEnabled(joint) || b2DistanceJoint_IsMotorEnabled(joint);
    b2DistanceJoint_SetSpringHertz(joint, frequency);
    b2DistanceJoint_EnableSpring(joint, free || frequency > 0.0F);

    // The impulse that held the length would go on acting on a joint that nothing holds, and Box2D clears it with the rest length.
    if (held && free && frequency == 0.0F) {
        b2DistanceJoint_SetRestLength(joint, b2DistanceJoint_GetRestLength(joint));
    }
}

void Joints2D::setLimits(Simulation2D& simulation, std::uint64_t id, float lower, float upper) {
    const b2JointId joint = b2LoadJointId(id);
    const float scale = simulation.getScale();
    switch (getType(simulation, id)) {
    case Joint2D::Type::Hinge:
        b2RevoluteJoint_SetLimits(joint, lower, upper);
        b2RevoluteJoint_EnableLimit(joint, true);
        break;
    case Joint2D::Type::Slider:
        b2PrismaticJoint_SetLimits(joint, lower / scale, upper / scale);
        b2PrismaticJoint_EnableLimit(joint, true);
        break;
    case Joint2D::Type::Wheel:
        b2WheelJoint_SetLimits(joint, lower / scale, upper / scale);
        b2WheelJoint_EnableLimit(joint, true);
        break;
    default:
        b2DistanceJoint_SetLimits(joint, std::max(lower / scale, Converter2D::kLinearSlop), std::max(upper / scale, Converter2D::kLinearSlop));
        b2DistanceJoint_EnableLimit(joint, true);
        setDistanceSpring(joint, b2DistanceJoint_GetSpringHertz(joint));
        break;
    }

    b2Joint_WakeBodies(joint);
}

Joint2D::Spring Joints2D::getSpring(const Simulation2D& simulation, std::uint64_t id) {
    const b2JointId joint = b2LoadJointId(id);
    switch (getType(simulation, id)) {
    case Joint2D::Type::Distance:
        return {.frequency = b2DistanceJoint_GetSpringHertz(joint), .damping = b2DistanceJoint_GetSpringDampingRatio(joint)};
    case Joint2D::Type::Wheel:
        return {.frequency = b2WheelJoint_GetSpringHertz(joint), .damping = b2WheelJoint_GetSpringDampingRatio(joint)};
    case Joint2D::Type::Target:
    case Joint2D::Type::Motor:
        return {.frequency = b2MotorJoint_GetLinearHertz(joint), .damping = b2MotorJoint_GetLinearDampingRatio(joint)};
    default:
        return {.frequency = b2WeldJoint_GetLinearHertz(joint), .damping = b2WeldJoint_GetLinearDampingRatio(joint)};
    }
}

// The spring of a motor or fixed joint pulls its position and its angle alike, and that of a target joint pulls its position alone.
void Joints2D::setSpring(Simulation2D& simulation, std::uint64_t id, const Joint2D::Spring& value) {
    const b2JointId joint = b2LoadJointId(id);
    switch (getType(simulation, id)) {
    case Joint2D::Type::Distance:
        b2DistanceJoint_SetSpringDampingRatio(joint, value.damping);
        setDistanceSpring(joint, value.frequency);
        break;
    case Joint2D::Type::Wheel:
        b2WheelJoint_SetSpringHertz(joint, value.frequency);
        b2WheelJoint_SetSpringDampingRatio(joint, value.damping);
        b2WheelJoint_EnableSpring(joint, value.frequency > 0.0F);
        break;
    case Joint2D::Type::Target:
        b2MotorJoint_SetLinearHertz(joint, value.frequency);
        b2MotorJoint_SetLinearDampingRatio(joint, value.damping);
        break;
    case Joint2D::Type::Motor:
        b2MotorJoint_SetLinearHertz(joint, value.frequency);
        b2MotorJoint_SetLinearDampingRatio(joint, value.damping);
        b2MotorJoint_SetAngularHertz(joint, value.frequency);
        b2MotorJoint_SetAngularDampingRatio(joint, value.damping);
        break;
    default:
        b2WeldJoint_SetLinearHertz(joint, value.frequency);
        b2WeldJoint_SetLinearDampingRatio(joint, value.damping);
        b2WeldJoint_SetAngularHertz(joint, value.frequency);
        b2WeldJoint_SetAngularDampingRatio(joint, value.damping);
        break;
    }

    b2Joint_WakeBodies(joint);
}

// A hinge or a slider drives at a velocity through its motor and toward a position through its spring, which the motor of position holds.
Joint2D::Motor Joints2D::getMotor(const Simulation2D& simulation, std::uint64_t id) {
    const b2JointId joint = b2LoadJointId(id);
    const float scale = simulation.getScale();
    Joint2D::Motor motor;
    Drive drive;
    switch (getType(simulation, id)) {
    case Joint2D::Type::Hinge:
        drive = getDrive(simulation, id);
        motor.state = drive.on ? Joint2D::MotorState::Velocity : b2RevoluteJoint_IsSpringEnabled(joint) ? Joint2D::MotorState::Position : Joint2D::MotorState::Off;
        motor.targetVelocity = drive.speed;
        motor.targetPosition = b2RevoluteJoint_GetTargetAngle(joint);
        motor.maxTorque = fromBox2D(drive.strength, scale * scale);
        motor.spring = {.frequency = b2RevoluteJoint_GetSpringHertz(joint), .damping = b2RevoluteJoint_GetSpringDampingRatio(joint)};
        break;
    case Joint2D::Type::Slider:
        drive = getDrive(simulation, id);
        motor.state = drive.on ? Joint2D::MotorState::Velocity : b2PrismaticJoint_IsSpringEnabled(joint) ? Joint2D::MotorState::Position : Joint2D::MotorState::Off;
        motor.targetVelocity = drive.speed * scale;
        motor.targetPosition = b2PrismaticJoint_GetTargetTranslation(joint) * scale;
        motor.maxForce = fromBox2D(drive.strength, scale);
        motor.spring = {.frequency = b2PrismaticJoint_GetSpringHertz(joint), .damping = b2PrismaticJoint_GetSpringDampingRatio(joint)};
        break;
    case Joint2D::Type::Wheel:
        motor.state = b2WheelJoint_IsMotorEnabled(joint) ? Joint2D::MotorState::Velocity : Joint2D::MotorState::Off;
        motor.targetVelocity = b2WheelJoint_GetTargetMotorSpeed(joint);
        motor.maxTorque = fromBox2D(b2WheelJoint_GetMaxMotorTorque(joint), scale * scale);
        break;
    case Joint2D::Type::Distance:
        motor.state = b2DistanceJoint_IsMotorEnabled(joint) ? Joint2D::MotorState::Velocity : Joint2D::MotorState::Off;
        motor.targetVelocity = b2DistanceJoint_GetTargetMotorSpeed(joint) * scale;
        motor.maxForce = fromBox2D(b2DistanceJoint_GetMaxMotorForce(joint), scale);
        break;
    default:
        motor.maxForce = fromBox2D(b2MotorJoint_GetMaxSpringForce(joint), scale);
        motor.maxTorque = fromBox2D(b2MotorJoint_GetMaxSpringTorque(joint), scale * scale);
        break;
    }

    return motor;
}

void Joints2D::setMotor(Simulation2D& simulation, std::uint64_t id, const Joint2D::Motor& value) {
    const b2JointId joint = b2LoadJointId(id);
    const float scale = simulation.getScale();
    const bool velocity = value.state == Joint2D::MotorState::Velocity;
    const bool position = value.state == Joint2D::MotorState::Position;
    switch (getType(simulation, id)) {
    case Joint2D::Type::Hinge:
        setDrive(simulation, id, {.on = velocity, .speed = value.targetVelocity, .strength = toBox2D(value.maxTorque, scale * scale)}, getFriction(simulation, id));
        b2RevoluteJoint_EnableSpring(joint, position);
        b2RevoluteJoint_SetSpringHertz(joint, value.spring.frequency);
        b2RevoluteJoint_SetSpringDampingRatio(joint, value.spring.damping);
        b2RevoluteJoint_SetTargetAngle(joint, value.targetPosition);
        break;
    case Joint2D::Type::Slider:
        setDrive(simulation, id, {.on = velocity, .speed = value.targetVelocity / scale, .strength = toBox2D(value.maxForce, scale)}, getFriction(simulation, id));
        b2PrismaticJoint_EnableSpring(joint, position);
        b2PrismaticJoint_SetSpringHertz(joint, value.spring.frequency);
        b2PrismaticJoint_SetSpringDampingRatio(joint, value.spring.damping);
        b2PrismaticJoint_SetTargetTranslation(joint, value.targetPosition / scale);
        break;
    case Joint2D::Type::Wheel:
        b2WheelJoint_EnableMotor(joint, velocity);
        b2WheelJoint_SetTargetMotorSpeed(joint, value.targetVelocity);
        b2WheelJoint_SetMaxMotorTorque(joint, toBox2D(value.maxTorque, scale * scale));
        break;
    case Joint2D::Type::Distance:
        b2DistanceJoint_EnableMotor(joint, velocity);
        setDistanceSpring(joint, b2DistanceJoint_GetSpringHertz(joint));
        b2DistanceJoint_SetTargetMotorSpeed(joint, value.targetVelocity / scale);
        b2DistanceJoint_SetMaxMotorForce(joint, toBox2D(value.maxForce, scale));
        break;
    case Joint2D::Type::Target: {
        const float force = value.maxForce < std::numeric_limits<float>::max() ? value.maxForce / scale : kTargetAcceleration * b2Body_GetMass(b2Joint_GetBodyB(joint));
        b2MotorJoint_SetMaxSpringForce(joint, force);
        b2MotorJoint_SetMaxVelocityTorque(joint, getTargetTurnFriction(b2Joint_GetBodyB(joint), force));
        break;
    }
    default:
        b2MotorJoint_SetMaxSpringForce(joint, toBox2D(value.maxForce, scale));
        b2MotorJoint_SetMaxSpringTorque(joint, toBox2D(value.maxTorque, scale * scale));
        break;
    }

    b2Joint_WakeBodies(joint);
}

// The first point of a joint to the world or of a target joint is the one on its first body, the second Box2D body, and the target of a target joint, its second point, and the offset of a motor joint are the frame of the joint on the first Box2D body.
math::Vec2 Joints2D::getVector(const Simulation2D& simulation, std::uint64_t id, JointVector which) {
    const b2JointId joint = b2LoadJointId(id);
    const float scale = simulation.getScale();
    const b2Vec2 pointA = b2Body_GetWorldPoint(b2Joint_GetBodyA(joint), b2Joint_GetLocalFrameA(joint).p);
    const b2Vec2 pointB = b2Body_GetWorldPoint(b2Joint_GetBodyB(joint), b2Joint_GetLocalFrameB(joint).p);
    const bool reversed = isReversed(simulation, joint);
    switch (which) {
    case JointVector::Point:
        return Converter2D::toPixels(reversed ? pointB : pointA, scale);
    case JointVector::SecondPoint:
        return Converter2D::toPixels(reversed ? pointA : pointB, scale);
    case JointVector::Target:
        return Converter2D::toPixels(pointA, scale);
    case JointVector::LinearOffset:
        break;
    }

    return Converter2D::toPixels(b2Joint_GetLocalFrameA(joint).p, scale);
}

void Joints2D::setVector(Simulation2D& simulation, std::uint64_t id, JointVector which, math::Vec2 value) {
    const b2JointId joint = b2LoadJointId(id);
    const b2Vec2 meters = Converter2D::toMeters(value, simulation.getScale());
    if (which == JointVector::Target) {
        b2Joint_SetLocalFrameA(joint, {.p = b2Body_GetLocalPoint(b2Joint_GetBodyA(joint), meters), .q = b2Rot_identity});
    } else {
        b2Joint_SetLocalFrameA(joint, {.p = meters, .q = b2Joint_GetLocalFrameA(joint).q});
    }

    b2Joint_WakeBodies(joint);
}

} // namespace haylen::physics2d::box2d
