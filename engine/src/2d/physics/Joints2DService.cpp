#include "2d/physics/Joints2DService.hpp"

#include <format>
#include <vector>

#include "2d/physics/Bodies2DService.hpp"
#include "2d/physics/ContractTypes2D.hpp"
#include "2d/physics/Worlds2DService.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/Simulation2D.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/EnumNames.hpp"
#include "physics/WorldCalls.hpp"

namespace haylen::physics2d {

Joints2DService::Joints2DService(Worlds2DService& worldsService, Bodies2DService& bodiesService) noexcept : JointsService(worldsService, bodiesService) {}

void Joints2DService::listJoints(HaylenHandle world, HaylenHandle body, HaylenSink joints) {
    const Body2D holder = requireBody(world, body);
    std::vector<Simulation2D::JointId> found;
    holder.getWorld()->getSimulation().collectBodyJoints(holder.getId(), found);
    for (const Simulation2D::JointId joint : found) {
        ContractTypes2D::write(joints, Simulation2DClient::JointEntry{.joint = joint});
    }
}

float Joints2DService::getValue(HaylenHandle world, HaylenHandle joint, Simulation2DClient::JointValue which) {
    using Value = Simulation2DClient::JointValue;
    const Value checked = core::ContractEnums::check(which, "number of a joint");
    // clang-format off
    return read(world, joint, [checked](const Joint2D& asked) {
        switch (checked) {
        case Value::LinearSeparation:
            return asked.getLinearSeparation();
        case Value::AngularSeparation:
            return asked.getAngularSeparation();
        case Value::BreakForce:
        case Value::BreakTorque:
            throw core::ContractError(HAYLEN_RESULT_INVALID, "The break limits of a 2D joint come from \"getBreakLimits\".");
        case Value::Angle:
            return asked.getAngle();
        case Value::Position:
            return asked.getPosition();
        case Value::Length:
            return asked.getLength();
        case Value::Lower:
            return asked.getLower();
        case Value::Upper:
            return asked.getUpper();
        case Value::RestLength:
            return asked.getRestLength();
        case Value::MotorForce:
            return asked.getMotorForce();
        case Value::MotorTorque:
            return asked.getMotorTorque();
        case Value::Friction:
            return asked.getFriction();
        case Value::AngularOffset:
            break;
        }

        return asked.getAngularOffset();
    });
    // clang-format on
}

void Joints2DService::setValue(HaylenHandle world, HaylenHandle joint, Simulation2DClient::JointValue which, float value) {
    using Value = Simulation2DClient::JointValue;
    switch (core::ContractEnums::check(which, "number of a joint")) {
    case Value::BreakForce:
    case Value::BreakTorque:
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The break limits of a 2D joint change through \"setBreakLimits\".");
    case Value::RestLength:
        change(world, joint, [value](Joint2D& changed) { changed.setRestLength(value); });
        return;
    case Value::AngularOffset:
        change(world, joint, [value](Joint2D& changed) { changed.setAngularOffset(value); });
        return;
    case Value::Friction:
        change(world, joint, [value](Joint2D& changed) { changed.setFriction(value); });
        return;
    default:
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The number \"{}\" of a 2D joint only reads. Set \"restLength\", \"angularOffset\" or \"friction\", and both limits together through \"setLimits\".", core::EnumNames<Value>::name(which)));
    }
}

math::Vec2 Joints2DService::getVector(HaylenHandle world, HaylenHandle joint, Simulation2DClient::JointVector which) {
    using Vector = Simulation2DClient::JointVector;
    const Vector checked = core::ContractEnums::check(which, "vector of a joint");
    // clang-format off
    return read(world, joint, [checked](const Joint2D& asked) {
        switch (checked) {
        case Vector::Point:
            return asked.getPoint();
        case Vector::SecondPoint:
            return asked.getSecondPoint();
        case Vector::Target:
            return asked.getTarget();
        case Vector::LinearOffset:
            break;
        }

        return asked.getLinearOffset();
    });
    // clang-format on
}

void Joints2DService::setVector(HaylenHandle world, HaylenHandle joint, Simulation2DClient::JointVector which, math::Vec2 value) {
    using Vector = Simulation2DClient::JointVector;
    switch (core::ContractEnums::check(which, "vector of a joint")) {
    case Vector::Target:
        change(world, joint, [value](Joint2D& changed) { changed.setTarget(value); });
        return;
    case Vector::LinearOffset:
        change(world, joint, [value](Joint2D& changed) { changed.setLinearOffset(value); });
        return;
    default:
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The vector \"{}\" of a 2D joint only reads. Set \"target\" or \"linearOffset\", and move the bodies of the joint to move its points.", core::EnumNames<Vector>::name(which)));
    }
}

Simulation2DClient::Motor Joints2DService::getMotor(HaylenHandle world, HaylenHandle joint) {
    return read(world, joint, [](const Joint2D& asked) { return ContractTypes2D::toContract(asked.getMotor()); });
}

void Joints2DService::setMotor(HaylenHandle world, HaylenHandle joint, const Simulation2DClient::Motor& motor) {
    change(world, joint, [&motor](Joint2D& changed) { changed.setMotor(toMotor(motor)); });
}

Simulation2DClient::Spring Joints2DService::getSpring(HaylenHandle world, HaylenHandle joint) {
    return read(world, joint, [](const Joint2D& asked) { return ContractTypes2D::toContract(asked.getSpring()); });
}

void Joints2DService::setSpring(HaylenHandle world, HaylenHandle joint, const Simulation2DClient::Spring& spring) {
    change(world, joint, [&spring](Joint2D& changed) { changed.setSpring(ContractTypes2D::fromContract(spring)); });
}

Simulation2DClient::Spring Joints2DService::getConstraintSpring(HaylenHandle world, HaylenHandle joint) {
    return read(world, joint, [](const Joint2D& asked) { return ContractTypes2D::toContract(asked.getConstraintSpring()); });
}

void Joints2DService::setConstraintSpring(HaylenHandle world, HaylenHandle joint, const Simulation2DClient::Spring& spring) {
    change(world, joint, [&spring](Joint2D& changed) { changed.setConstraintSpring(ContractTypes2D::fromContract(spring)); });
}

// A field that stays zero takes the default of the engine, besides the axis, which only sliders and wheels read and which they refuse at zero.
Joint2D::Options Joints2DService::toOptions(PhysicsWorld2D&, const Joints2DClient::Options& options) const {
    Joint2D::Options made{.point = options.point, .axis = options.axis, .friction = options.friction, .spring = ContractTypes2D::fromContract(options.spring), .restLength = options.restLength, .collideConnected = options.collideConnected, .enabled = !options.disabled};
    if (options.hasSecondPoint) {
        made.secondPoint = options.secondPoint;
    }

    if (options.hasLimits) {
        made.lower = options.lower;
        made.upper = options.upper;
    }

    if (options.hasMotor) {
        made.motor = toMotor(options.motor);
    }

    made.breakForce = toLimit(options.breakForce);
    made.breakTorque = toLimit(options.breakTorque);
    return made;
}

Joint2D::Motor Joints2DService::toMotor(const Simulation2DClient::Motor& motor) {
    static_cast<void>(core::ContractEnums::check(motor.state, "state of a motor"));
    return ContractTypes2D::fromContract(motor);
}

} // namespace haylen::physics2d
