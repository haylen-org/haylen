#include "2d/physics/box2d/Joints2D.hpp"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <limits>

#include "2d/physics/box2d/Converter2D.hpp"
#include "2d/physics/box2d/Simulation2D.hpp"

namespace haylen::physics2d::box2d {

std::uint64_t Joints2D::add(Simulation2D& simulation, Joint2D::Type type, std::uint64_t first, std::uint64_t second, const Joint2D::Options& options) {
    const float scale = simulation.getScale();
    const b2WorldId world = simulation.getWorld();
    const b2BodyId a = b2LoadBodyId(first);
    const b2BodyId b = b2LoadBodyId(second);
    const b2Vec2 anchorA = Converter2D::toMeters(options.anchorA, scale);
    const b2Vec2 anchorB = Converter2D::toMeters(options.anchorB, scale);
    const float maxForce = options.maxMotorForce / scale;
    const float maxTorque = options.maxMotorTorque / (scale * scale);

    // Both frames sit on the anchor, turned along the axis in the world, so every joint measures its angle from the pose the bodies have now, and the x axis of the first frame is the slide axis of prismatic and wheel joints.
    const math::Vec2 direction = type == Joint2D::Type::Prismatic || type == Joint2D::Type::Wheel ? options.axis.getNormalized() : math::Vec2{1.0F, 0.0F};
    const b2Vec2 axis = b2Body_GetLocalVector(a, {direction.x, direction.y});
    b2JointDef base = b2DefaultFilterJointDef().base;
    base.bodyIdA = a;
    base.bodyIdB = b;
    base.localFrameA = {.p = b2Body_GetLocalPoint(a, anchorA), .q = {.c = axis.x, .s = axis.y}};
    base.localFrameB = {.p = b2Body_GetLocalPoint(b, anchorA), .q = b2InvMulRot(b2Body_GetRotation(b), b2MulRot(b2Body_GetRotation(a), base.localFrameA.q))};
    base.forceThreshold = options.breakForce ? *options.breakForce / scale : FLT_MAX;
    base.torqueThreshold = options.breakTorque ? *options.breakTorque / (scale * scale) : FLT_MAX;
    base.collideConnected = options.collideConnected;
    b2JointId joint{};

    switch (type) {
    case Joint2D::Type::Distance: {
        b2DistanceJointDef def = b2DefaultDistanceJointDef();
        def.base = base;
        def.base.localFrameB.p = b2Body_GetLocalPoint(b, anchorB);
        def.length = options.length / scale;
        def.enableSpring = options.enableSpring;
        def.hertz = options.hertz;
        def.dampingRatio = options.dampingRatio;
        def.enableLimit = options.enableLimit;
        def.minLength = std::max(options.lower / scale, Converter2D::kLinearSlop);
        def.maxLength = std::max(options.upper / scale, def.minLength);
        def.enableMotor = options.enableMotor;
        def.motorSpeed = options.motorSpeed / scale;
        def.maxMotorForce = maxForce;
        joint = b2CreateDistanceJoint(world, &def);
        break;
    }
    case Joint2D::Type::Revolute: {
        b2RevoluteJointDef def = b2DefaultRevoluteJointDef();
        def.base = base;
        def.enableLimit = options.enableLimit;
        def.lowerAngle = options.lower;
        def.upperAngle = options.upper;
        def.enableMotor = options.enableMotor;
        def.motorSpeed = options.motorSpeed;
        def.maxMotorTorque = maxTorque;
        def.enableSpring = options.enableSpring;
        def.hertz = options.hertz;
        def.dampingRatio = options.dampingRatio;
        def.targetAngle = options.targetAngle;
        joint = b2CreateRevoluteJoint(world, &def);
        break;
    }
    case Joint2D::Type::Prismatic: {
        b2PrismaticJointDef def = b2DefaultPrismaticJointDef();
        def.base = base;
        def.enableLimit = options.enableLimit;
        def.lowerTranslation = options.lower / scale;
        def.upperTranslation = options.upper / scale;
        def.enableMotor = options.enableMotor;
        def.motorSpeed = options.motorSpeed / scale;
        def.maxMotorForce = maxForce;
        def.enableSpring = options.enableSpring;
        def.hertz = options.hertz;
        def.dampingRatio = options.dampingRatio;
        def.targetTranslation = options.targetTranslation / scale;
        joint = b2CreatePrismaticJoint(world, &def);
        break;
    }
    case Joint2D::Type::Weld: {
        b2WeldJointDef def = b2DefaultWeldJointDef();
        def.base = base;
        def.linearHertz = options.hertz;
        def.angularHertz = options.hertz;
        def.linearDampingRatio = options.dampingRatio;
        def.angularDampingRatio = options.dampingRatio;
        joint = b2CreateWeldJoint(world, &def);
        break;
    }
    case Joint2D::Type::Wheel: {
        b2WheelJointDef def = b2DefaultWheelJointDef();
        def.base = base;
        def.enableSpring = options.enableSpring;
        def.hertz = options.hertz;
        def.dampingRatio = options.dampingRatio;
        def.enableLimit = options.enableLimit;
        def.lowerTranslation = options.lower / scale;
        def.upperTranslation = options.upper / scale;
        def.enableMotor = options.enableMotor;
        def.motorSpeed = options.motorSpeed;
        def.maxMotorTorque = maxTorque;
        joint = b2CreateWheelJoint(world, &def);
        break;
    }
    case Joint2D::Type::Mouse: {
        // A mouse joint is a motor joint whose spring pulls the grabbed point of the second body toward a target held by the first, and whose turning friction keeps the body from spinning around the point.
        b2MotorJointDef def = b2DefaultMotorJointDef();
        def.base = base;
        def.base.localFrameA = {.p = b2Body_GetLocalPoint(a, anchorB), .q = b2Rot_identity};
        def.base.localFrameB = {.p = b2Body_GetLocalPoint(b, anchorB), .q = b2Rot_identity};
        def.linearHertz = options.hertz > 0.0F ? options.hertz : kMouseHertz;
        def.linearDampingRatio = options.dampingRatio > 0.0F ? options.dampingRatio : kMouseDampingRatio;
        def.maxSpringForce = maxForce > 0.0F ? maxForce : kMouseAcceleration * b2Body_GetMass(b);
        def.maxVelocityTorque = getMouseTurnFriction(b, def.maxSpringForce);
        joint = b2CreateMotorJoint(world, &def);
        simulation.mouseJoints.insert(b2StoreJointId(joint));
        break;
    }
    case Joint2D::Type::Motor: {
        // The spring of a motor joint pulls the origin of the second body toward the offset it has now in the space of the first.
        b2MotorJointDef def = b2DefaultMotorJointDef();
        def.base = base;
        def.base.localFrameA = {.p = b2Body_GetLocalPoint(a, b2Body_GetPosition(b)), .q = b2InvMulRot(b2Body_GetRotation(a), b2Body_GetRotation(b))};
        def.base.localFrameB = b2Transform_identity;
        def.linearHertz = options.hertz > 0.0F ? options.hertz : kMotorHertz;
        def.angularHertz = def.linearHertz;
        def.linearDampingRatio = options.dampingRatio > 0.0F ? options.dampingRatio : kMotorDampingRatio;
        def.angularDampingRatio = def.linearDampingRatio;
        def.maxSpringForce = maxForce;
        def.maxSpringTorque = maxTorque;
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

    return b2StoreJointId(joint);
}

// A share of the pull of a mouse joint at the radius of gyration of its body, the distance at which the mass of the body turns as it does.
float Joints2D::getMouseTurnFriction(b2BodyId body, float force) {
    const b2MassData mass = b2Body_GetMassData(body);
    return mass.mass > 0.0F ? kMouseTurnFriction * std::sqrt(mass.rotationalInertia / mass.mass) * force : 0.0F;
}

Joint2D::Type Joints2D::getType(const Simulation2D& simulation, std::uint64_t id) {
    switch (b2Joint_GetType(b2LoadJointId(id))) {
    case b2_distanceJoint:
        return Joint2D::Type::Distance;
    case b2_revoluteJoint:
        return Joint2D::Type::Revolute;
    case b2_prismaticJoint:
        return Joint2D::Type::Prismatic;
    case b2_weldJoint:
        return Joint2D::Type::Weld;
    case b2_wheelJoint:
        return Joint2D::Type::Wheel;
    case b2_motorJoint:
        return simulation.isMouseJoint(id) ? Joint2D::Type::Mouse : Joint2D::Type::Motor;
    default:
        return Joint2D::Type::Filter;
    }
}

// A joint without a break limit holds the largest float as its threshold, and Box2D reports an awake joint whose load reaches its threshold, so a new limit wakes the joint.
float Joints2D::getValue(const Simulation2D& simulation, std::uint64_t id, JointValue which) {
    const b2JointId joint = b2LoadJointId(id);
    const float scale = simulation.getScale();
    float hertz = 0.0F;
    float dampingRatio = 0.0F;
    switch (which) {
    case JointValue::ConstraintTorque:
        return b2Joint_GetConstraintTorque(joint) * scale * scale;
    case JointValue::LinearSeparation:
        return b2Joint_GetLinearSeparation(joint) * scale;
    case JointValue::AngularSeparation:
        return b2Joint_GetAngularSeparation(joint);
    case JointValue::ConstraintHertz:
        b2Joint_GetConstraintTuning(joint, &hertz, &dampingRatio);
        return hertz;
    case JointValue::ConstraintDampingRatio:
        b2Joint_GetConstraintTuning(joint, &hertz, &dampingRatio);
        return dampingRatio;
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
    case JointValue::Translation:
        return b2PrismaticJoint_GetCurrentTranslation(joint) * scale;
    case JointValue::CurrentLength:
        return b2DistanceJoint_GetCurrentLength(joint) * scale;
    case JointValue::Lower:
    case JointValue::Upper:
        return getLimit(simulation, joint, which);
    case JointValue::MotorSpeed:
    case JointValue::MaxMotorForce:
    case JointValue::MaxMotorTorque:
    case JointValue::MotorForce:
    case JointValue::MotorTorque:
        return getMotor(simulation, joint, which);
    case JointValue::Hertz:
    case JointValue::DampingRatio:
        return getSpring(simulation, joint, which);
    case JointValue::Length:
        return b2DistanceJoint_GetRestLength(joint) * scale;
    case JointValue::TargetAngle:
        return b2RevoluteJoint_GetTargetAngle(joint);
    case JointValue::TargetTranslation:
        return b2PrismaticJoint_GetTargetTranslation(joint) * scale;
    case JointValue::AngularOffset: {
        const b2Rot rotation = b2Joint_GetLocalFrameA(joint).q;
        return std::atan2(rotation.s, rotation.c);
    }
    }

    return 0.0F;
}

void Joints2D::setValue(Simulation2D& simulation, std::uint64_t id, JointValue which, float value) {
    const b2JointId joint = b2LoadJointId(id);
    const float scale = simulation.getScale();
    float hertz = 0.0F;
    float dampingRatio = 0.0F;
    b2Joint_GetConstraintTuning(joint, &hertz, &dampingRatio);
    switch (which) {
    case JointValue::ConstraintHertz:
        b2Joint_SetConstraintTuning(joint, value, dampingRatio);
        break;
    case JointValue::ConstraintDampingRatio:
        b2Joint_SetConstraintTuning(joint, hertz, value);
        break;
    case JointValue::BreakForce:
        b2Joint_SetForceThreshold(joint, std::isinf(value) ? FLT_MAX : value / scale);
        break;
    case JointValue::BreakTorque:
        b2Joint_SetTorqueThreshold(joint, std::isinf(value) ? FLT_MAX : value / (scale * scale));
        break;
    case JointValue::MotorSpeed:
    case JointValue::MaxMotorForce:
    case JointValue::MaxMotorTorque:
        setMotor(simulation, joint, which, value);
        break;
    case JointValue::Hertz:
    case JointValue::DampingRatio:
        setSpring(simulation, joint, which, value);
        break;
    case JointValue::Length:
        b2DistanceJoint_SetRestLength(joint, value / scale);
        break;
    case JointValue::TargetAngle:
        b2RevoluteJoint_SetTargetAngle(joint, value);
        break;
    case JointValue::TargetTranslation:
        b2PrismaticJoint_SetTargetTranslation(joint, value / scale);
        break;
    case JointValue::AngularOffset:
        b2Joint_SetLocalFrameA(joint, {.p = b2Joint_GetLocalFrameA(joint).p, .q = {.c = std::cos(value), .s = std::sin(value)}});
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
    case Joint2D::Type::Revolute:
        return lower ? b2RevoluteJoint_GetLowerLimit(joint) : b2RevoluteJoint_GetUpperLimit(joint);
    case Joint2D::Type::Prismatic:
        return (lower ? b2PrismaticJoint_GetLowerLimit(joint) : b2PrismaticJoint_GetUpperLimit(joint)) * scale;
    case Joint2D::Type::Wheel:
        return (lower ? b2WheelJoint_GetLowerLimit(joint) : b2WheelJoint_GetUpperLimit(joint)) * scale;
    default:
        return (lower ? b2DistanceJoint_GetLowerLimit(joint) : b2DistanceJoint_GetUpperLimit(joint)) * scale;
    }
}

void Joints2D::setLimits(Simulation2D& simulation, std::uint64_t id, float lower, float upper) {
    const b2JointId joint = b2LoadJointId(id);
    const float scale = simulation.getScale();
    switch (getType(simulation, id)) {
    case Joint2D::Type::Revolute:
        b2RevoluteJoint_SetLimits(joint, lower, upper);
        break;
    case Joint2D::Type::Prismatic:
        b2PrismaticJoint_SetLimits(joint, lower / scale, upper / scale);
        break;
    case Joint2D::Type::Wheel:
        b2WheelJoint_SetLimits(joint, lower / scale, upper / scale);
        break;
    default:
        b2DistanceJoint_SetLimits(joint, std::max(lower / scale, Converter2D::kLinearSlop), std::max(upper / scale, Converter2D::kLinearSlop));
        break;
    }

    b2Joint_WakeBodies(joint);
}

float Joints2D::getMotor(const Simulation2D& simulation, b2JointId joint, JointValue which) {
    const float scale = simulation.getScale();
    const Joint2D::Type type = getType(simulation, b2StoreJointId(joint));
    switch (which) {
    case JointValue::MotorSpeed:
        switch (type) {
        case Joint2D::Type::Revolute:
            return b2RevoluteJoint_GetTargetMotorSpeed(joint);
        case Joint2D::Type::Prismatic:
            return b2PrismaticJoint_GetTargetMotorSpeed(joint) * scale;
        case Joint2D::Type::Wheel:
            return b2WheelJoint_GetTargetMotorSpeed(joint);
        default:
            return b2DistanceJoint_GetTargetMotorSpeed(joint) * scale;
        }
    case JointValue::MaxMotorForce:
        switch (type) {
        case Joint2D::Type::Prismatic:
            return b2PrismaticJoint_GetMaxMotorForce(joint) * scale;
        case Joint2D::Type::Distance:
            return b2DistanceJoint_GetMaxMotorForce(joint) * scale;
        default:
            return b2MotorJoint_GetMaxSpringForce(joint) * scale;
        }
    case JointValue::MaxMotorTorque:
        switch (type) {
        case Joint2D::Type::Revolute:
            return b2RevoluteJoint_GetMaxMotorTorque(joint) * scale * scale;
        case Joint2D::Type::Wheel:
            return b2WheelJoint_GetMaxMotorTorque(joint) * scale * scale;
        default:
            return b2MotorJoint_GetMaxSpringTorque(joint) * scale * scale;
        }
    case JointValue::MotorForce:
        return (type == Joint2D::Type::Prismatic ? b2PrismaticJoint_GetCurrentMotorForce(joint) : b2DistanceJoint_GetCurrentMotorForce(joint)) * scale;
    default:
        return (type == Joint2D::Type::Revolute ? b2RevoluteJoint_GetCurrentMotorTorque(joint) : b2WheelJoint_GetCurrentMotorTorque(joint)) * scale * scale;
    }
}

void Joints2D::setMotor(Simulation2D& simulation, b2JointId joint, JointValue which, float value) {
    const float scale = simulation.getScale();
    const Joint2D::Type type = getType(simulation, b2StoreJointId(joint));
    if (which == JointValue::MotorSpeed) {
        switch (type) {
        case Joint2D::Type::Revolute:
            b2RevoluteJoint_SetTargetMotorSpeed(joint, value);
            break;
        case Joint2D::Type::Prismatic:
            b2PrismaticJoint_SetTargetMotorSpeed(joint, value / scale);
            break;
        case Joint2D::Type::Wheel:
            b2WheelJoint_SetTargetMotorSpeed(joint, value);
            break;
        default:
            b2DistanceJoint_SetTargetMotorSpeed(joint, value / scale);
            break;
        }

        return;
    }

    if (which == JointValue::MaxMotorForce) {
        const float force = value / scale;
        switch (type) {
        case Joint2D::Type::Prismatic:
            b2PrismaticJoint_SetMaxMotorForce(joint, force);
            break;
        case Joint2D::Type::Distance:
            b2DistanceJoint_SetMaxMotorForce(joint, force);
            break;
        case Joint2D::Type::Mouse:
            b2MotorJoint_SetMaxSpringForce(joint, force);
            b2MotorJoint_SetMaxVelocityTorque(joint, getMouseTurnFriction(b2Joint_GetBodyB(joint), force));
            break;
        default:
            b2MotorJoint_SetMaxSpringForce(joint, force);
            break;
        }

        return;
    }

    const float torque = value / (scale * scale);
    switch (type) {
    case Joint2D::Type::Revolute:
        b2RevoluteJoint_SetMaxMotorTorque(joint, torque);
        break;
    case Joint2D::Type::Wheel:
        b2WheelJoint_SetMaxMotorTorque(joint, torque);
        break;
    default:
        b2MotorJoint_SetMaxSpringTorque(joint, torque);
        break;
    }
}

float Joints2D::getSpring(const Simulation2D& simulation, b2JointId joint, JointValue which) {
    const bool hertz = which == JointValue::Hertz;
    switch (getType(simulation, b2StoreJointId(joint))) {
    case Joint2D::Type::Distance:
        return hertz ? b2DistanceJoint_GetSpringHertz(joint) : b2DistanceJoint_GetSpringDampingRatio(joint);
    case Joint2D::Type::Revolute:
        return hertz ? b2RevoluteJoint_GetSpringHertz(joint) : b2RevoluteJoint_GetSpringDampingRatio(joint);
    case Joint2D::Type::Prismatic:
        return hertz ? b2PrismaticJoint_GetSpringHertz(joint) : b2PrismaticJoint_GetSpringDampingRatio(joint);
    case Joint2D::Type::Wheel:
        return hertz ? b2WheelJoint_GetSpringHertz(joint) : b2WheelJoint_GetSpringDampingRatio(joint);
    case Joint2D::Type::Mouse:
    case Joint2D::Type::Motor:
        return hertz ? b2MotorJoint_GetLinearHertz(joint) : b2MotorJoint_GetLinearDampingRatio(joint);
    default:
        return hertz ? b2WeldJoint_GetLinearHertz(joint) : b2WeldJoint_GetLinearDampingRatio(joint);
    }
}

// The spring of a motor or weld joint pulls its position and its angle alike, and that of a mouse joint pulls its position alone.
void Joints2D::setSpring(const Simulation2D& simulation, b2JointId joint, JointValue which, float value) {
    const bool hertz = which == JointValue::Hertz;
    switch (getType(simulation, b2StoreJointId(joint))) {
    case Joint2D::Type::Distance:
        hertz ? b2DistanceJoint_SetSpringHertz(joint, value) : b2DistanceJoint_SetSpringDampingRatio(joint, value);
        break;
    case Joint2D::Type::Revolute:
        hertz ? b2RevoluteJoint_SetSpringHertz(joint, value) : b2RevoluteJoint_SetSpringDampingRatio(joint, value);
        break;
    case Joint2D::Type::Prismatic:
        hertz ? b2PrismaticJoint_SetSpringHertz(joint, value) : b2PrismaticJoint_SetSpringDampingRatio(joint, value);
        break;
    case Joint2D::Type::Wheel:
        hertz ? b2WheelJoint_SetSpringHertz(joint, value) : b2WheelJoint_SetSpringDampingRatio(joint, value);
        break;
    case Joint2D::Type::Mouse:
        hertz ? b2MotorJoint_SetLinearHertz(joint, value) : b2MotorJoint_SetLinearDampingRatio(joint, value);
        break;
    case Joint2D::Type::Motor:
        hertz ? b2MotorJoint_SetLinearHertz(joint, value) : b2MotorJoint_SetLinearDampingRatio(joint, value);
        hertz ? b2MotorJoint_SetAngularHertz(joint, value) : b2MotorJoint_SetAngularDampingRatio(joint, value);
        break;
    default:
        hertz ? b2WeldJoint_SetLinearHertz(joint, value) : b2WeldJoint_SetLinearDampingRatio(joint, value);
        hertz ? b2WeldJoint_SetAngularHertz(joint, value) : b2WeldJoint_SetAngularDampingRatio(joint, value);
        break;
    }
}

// The target of a mouse joint and the offset of a motor joint are the frame of the joint on the first body.
math::Vec2 Joints2D::getVector(const Simulation2D& simulation, std::uint64_t id, JointVector which) {
    const b2JointId joint = b2LoadJointId(id);
    const float scale = simulation.getScale();
    switch (which) {
    case JointVector::AnchorA:
    case JointVector::Target:
        return Converter2D::toPixels(b2Body_GetWorldPoint(b2Joint_GetBodyA(joint), b2Joint_GetLocalFrameA(joint).p), scale);
    case JointVector::AnchorB:
        return Converter2D::toPixels(b2Body_GetWorldPoint(b2Joint_GetBodyB(joint), b2Joint_GetLocalFrameB(joint).p), scale);
    case JointVector::ConstraintForce:
        return Converter2D::toPixels(b2Joint_GetConstraintForce(joint), scale);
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

bool Joints2D::getFlag(const Simulation2D& simulation, std::uint64_t id, JointFlag which) {
    const b2JointId joint = b2LoadJointId(id);
    const Joint2D::Type type = getType(simulation, id);
    switch (which) {
    case JointFlag::Limit:
        switch (type) {
        case Joint2D::Type::Revolute:
            return b2RevoluteJoint_IsLimitEnabled(joint);
        case Joint2D::Type::Prismatic:
            return b2PrismaticJoint_IsLimitEnabled(joint);
        case Joint2D::Type::Wheel:
            return b2WheelJoint_IsLimitEnabled(joint);
        default:
            return b2DistanceJoint_IsLimitEnabled(joint);
        }
    case JointFlag::Motor:
        switch (type) {
        case Joint2D::Type::Revolute:
            return b2RevoluteJoint_IsMotorEnabled(joint);
        case Joint2D::Type::Prismatic:
            return b2PrismaticJoint_IsMotorEnabled(joint);
        case Joint2D::Type::Wheel:
            return b2WheelJoint_IsMotorEnabled(joint);
        default:
            return b2DistanceJoint_IsMotorEnabled(joint);
        }
    case JointFlag::Spring:
        break;
    }

    switch (type) {
    case Joint2D::Type::Distance:
        return b2DistanceJoint_IsSpringEnabled(joint);
    case Joint2D::Type::Revolute:
        return b2RevoluteJoint_IsSpringEnabled(joint);
    case Joint2D::Type::Prismatic:
        return b2PrismaticJoint_IsSpringEnabled(joint);
    case Joint2D::Type::Wheel:
        return b2WheelJoint_IsSpringEnabled(joint);
    default:
        return true;
    }
}

void Joints2D::setFlag(Simulation2D& simulation, std::uint64_t id, JointFlag which, bool value) {
    const b2JointId joint = b2LoadJointId(id);
    const Joint2D::Type type = getType(simulation, id);
    switch (which) {
    case JointFlag::Limit:
        switch (type) {
        case Joint2D::Type::Revolute:
            b2RevoluteJoint_EnableLimit(joint, value);
            break;
        case Joint2D::Type::Prismatic:
            b2PrismaticJoint_EnableLimit(joint, value);
            break;
        case Joint2D::Type::Wheel:
            b2WheelJoint_EnableLimit(joint, value);
            break;
        default:
            b2DistanceJoint_EnableLimit(joint, value);
            break;
        }

        break;
    case JointFlag::Motor:
        switch (type) {
        case Joint2D::Type::Revolute:
            b2RevoluteJoint_EnableMotor(joint, value);
            break;
        case Joint2D::Type::Prismatic:
            b2PrismaticJoint_EnableMotor(joint, value);
            break;
        case Joint2D::Type::Wheel:
            b2WheelJoint_EnableMotor(joint, value);
            break;
        default:
            b2DistanceJoint_EnableMotor(joint, value);
            break;
        }

        break;
    case JointFlag::Spring:
        switch (type) {
        case Joint2D::Type::Distance:
            b2DistanceJoint_EnableSpring(joint, value);
            break;
        case Joint2D::Type::Revolute:
            b2RevoluteJoint_EnableSpring(joint, value);
            break;
        case Joint2D::Type::Prismatic:
            b2PrismaticJoint_EnableSpring(joint, value);
            break;
        default:
            b2WheelJoint_EnableSpring(joint, value);
            break;
        }

        break;
    }

    b2Joint_WakeBodies(joint);
}

} // namespace haylen::physics2d::box2d
