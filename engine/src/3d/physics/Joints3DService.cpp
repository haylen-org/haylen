#include "3d/physics/Joints3DService.hpp"

#include <format>
#include <vector>

#include "3d/physics/Bodies3DService.hpp"
#include "3d/physics/ContractTypes3D.hpp"
#include "3d/physics/Worlds3DService.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/Simulation3D.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/EnumNames.hpp"

namespace haylen::physics3d {

Joints3DService::Joints3DService(Worlds3DService& worldsService, Bodies3DService& bodiesService) noexcept : JointsService(worldsService, bodiesService) {}

void Joints3DService::listJoints(HaylenHandle world, HaylenHandle body, HaylenSink joints) {
    const Body holder = requireBody(world, body);
    const Simulation3D& simulation = holder.getWorld()->getSimulation();
    std::vector<Simulation3D::JointId> every;
    simulation.collectJoints(every);
    std::erase_if(every, [&simulation, id = holder.getId()](Simulation3D::JointId joint) { return !holds(simulation, joint, id); });
    for (const Simulation3D::JointId joint : every) {
        ContractTypes3D::write(joints, Simulation3DClient::JointEntry{.joint = joint});
    }
}

bool Joints3DService::holds(const Simulation3D& simulation, Simulation3D::JointId joint, Simulation3D::BodyId body) {
    const auto [first, second] = simulation.getJointBodies(joint);
    return first == body || second == body;
}

bool Joints3DService::isEnabled(HaylenHandle world, HaylenHandle joint) {
    return require(world, joint).isEnabled();
}

void Joints3DService::enable(HaylenHandle world, HaylenHandle joint) {
    change(world, joint, [](Joint& changed) { changed.setEnabled(true); });
}

void Joints3DService::disable(HaylenHandle world, HaylenHandle joint) {
    change(world, joint, [](Joint& changed) { changed.setEnabled(false); });
}

std::int32_t Joints3DService::getPriority(HaylenHandle world, HaylenHandle joint) {
    return require(world, joint).getPriority();
}

void Joints3DService::setPriority(HaylenHandle world, HaylenHandle joint, std::int32_t priority) {
    change(world, joint, [priority](Joint& changed) { changed.setPriority(priority); });
}

float Joints3DService::getValue(HaylenHandle world, HaylenHandle joint, Simulation3DClient::JointValue which) {
    using Value = Simulation3DClient::JointValue;
    const Value checked = core::ContractEnums::check(which, "number of a joint");
    // clang-format off
    return read(world, joint, [checked](const Joint& asked) {
        switch (checked) {
        case Value::Lower:
            return asked.getLower();
        case Value::Upper:
            return asked.getUpper();
        case Value::Friction:
            return asked.getFriction();
        case Value::HalfConeAngle:
            return asked.getHalfConeAngle();
        case Value::PlaneHalfConeAngle:
            return asked.getPlaneHalfConeAngle();
        case Value::Ratio:
            return asked.getRatio();
        case Value::Angle:
            return asked.getAngle();
        case Value::Position:
            return asked.getPosition();
        case Value::Length:
            return asked.getLength();
        case Value::Fraction:
            break;
        }

        return asked.getFraction();
    });
    // clang-format on
}

void Joints3DService::setValue(HaylenHandle world, HaylenHandle joint, Simulation3DClient::JointValue which, float value) {
    using Value = Simulation3DClient::JointValue;
    switch (core::ContractEnums::check(which, "number of a joint")) {
    case Value::Friction:
        change(world, joint, [value](Joint& changed) { changed.setFriction(value); });
        return;
    case Value::HalfConeAngle:
        change(world, joint, [value](Joint& changed) { changed.setHalfConeAngle(value); });
        return;
    case Value::PlaneHalfConeAngle:
        change(world, joint, [value](Joint& changed) { changed.setPlaneHalfConeAngle(value); });
        return;
    default:
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The number \"{}\" of a 3D joint only reads. Set \"friction\", \"halfConeAngle\" or \"planeHalfConeAngle\", and both limits together through \"setLimits\".", core::EnumNames<Value>::name(which)));
    }
}

Simulation3DClient::Spring Joints3DService::getLimitSpring(HaylenHandle world, HaylenHandle joint) {
    return read(world, joint, [](const Joint& asked) { return ContractTypes3D::toContract(asked.getLimitSpring()); });
}

void Joints3DService::setLimitSpring(HaylenHandle world, HaylenHandle joint, const Simulation3DClient::Spring& spring) {
    check(spring);
    change(world, joint, [&spring](Joint& changed) { changed.setLimitSpring(ContractTypes3D::fromContract(spring)); });
}

Simulation3DClient::Motor Joints3DService::getMotor(HaylenHandle world, HaylenHandle joint, Simulation3DClient::MotorSlot slot) {
    const auto asked = ContractTypes3D::toEnum<Joint::MotorSlot>(core::ContractEnums::check(slot, "motor of a joint"));
    return read(world, joint, [asked](const Joint& driven) { return ContractTypes3D::toContract(driven.getMotor(asked)); });
}

void Joints3DService::setMotor(HaylenHandle world, HaylenHandle joint, Simulation3DClient::MotorSlot slot, const Simulation3DClient::Motor& motor) {
    const auto changing = ContractTypes3D::toEnum<Joint::MotorSlot>(core::ContractEnums::check(slot, "motor of a joint"));
    check(motor);
    change(world, joint, [changing, &motor](Joint& changed) { changed.setMotor(ContractTypes3D::fromContract(motor), changing); });
}

math::Quat Joints3DService::getTargetRotation(HaylenHandle world, HaylenHandle joint) {
    return read(world, joint, [](const Joint& asked) { return asked.getTargetRotation(); });
}

void Joints3DService::setTargetRotation(HaylenHandle world, HaylenHandle joint, math::Quat rotation) {
    change(world, joint, [&rotation](Joint& changed) { changed.setTargetRotation(rotation); });
}

math::Vec3 Joints3DService::getTargetAngularVelocity(HaylenHandle world, HaylenHandle joint) {
    return read(world, joint, [](const Joint& asked) { return asked.getTargetAngularVelocity(); });
}

void Joints3DService::setTargetAngularVelocity(HaylenHandle world, HaylenHandle joint, math::Vec3 velocity) {
    change(world, joint, [velocity](Joint& changed) { changed.setTargetAngularVelocity(velocity); });
}

Simulation3DClient::AxisSettings Joints3DService::getAxis(HaylenHandle world, HaylenHandle joint, Simulation3DClient::JointAxis axis) {
    const auto asked = core::ContractEnums::convert<Joint::Axis>(axis, "axis of a joint");
    return read(world, joint, [asked](const Joint& held) { return ContractTypes3D::toContract(held.getAxis(asked)); });
}

void Joints3DService::setAxis(HaylenHandle world, HaylenHandle joint, Simulation3DClient::JointAxis axis, const Simulation3DClient::AxisSettings& settings) {
    const auto changing = core::ContractEnums::convert<Joint::Axis>(axis, "axis of a joint");
    check(settings);
    change(world, joint, [changing, &settings](Joint& changed) { changed.setAxis(changing, ContractTypes3D::fromContract(settings)); });
}

// A field that stays zero takes the default of the engine, besides the directions, which the types that read them refuse at zero.
Joint3D::Options Joints3DService::toOptions(World& world, const Joints3DClient::Options& options) const {
    check(options.limitSpring);
    check(options.motor);
    check(options.swingMotor);
    for (const HaylenPhysics3DSimulation3DAxisSettings& axis : options.axes) {
        check(Simulation3DClient::AxisSettings::fromC(axis));
    }

    if (options.hasPath) {
        static_cast<void>(core::ContractEnums::check(options.path.kind, "kind of a path"));
    }

    const bool turns = options.targetRotation != math::Quat{0.0F, 0.0F, 0.0F, 0.0F};
    // clang-format off
    Joint::Options made = ContractTypes3D::fromContract(Simulation3DClient::JointOptions{
        .point = options.point,
        .hasSecondPoint = options.hasSecondPoint,
        .secondPoint = options.secondPoint,
        .axis = options.axis,
        .normal = options.normal,
        .secondAxis = options.secondAxis,
        .hasLower = options.hasLimits,
        .lower = options.lower,
        .hasUpper = options.hasLimits,
        .upper = options.upper,
        .limitSpring = options.limitSpring,
        .friction = options.friction,
        .halfConeAngle = options.halfConeAngle,
        .planeHalfConeAngle = options.planeHalfConeAngle,
        .motor = options.motor,
        .swingMotor = options.swingMotor,
        .targetRotation = turns ? options.targetRotation : math::Quat::identity(),
        .targetAngularVelocity = options.targetAngularVelocity,
        .axes = options.axes,
        .hasPath = options.hasPath,
        .path = options.path,
        .pathRotation = core::ContractEnums::check(options.pathRotation, "turn of a body on a path"),
        .pathFraction = options.pathFraction,
        .ratio = options.ratio != 0.0F ? options.ratio : 1.0F,
        .fixedPoint = options.fixedPoint,
        .secondFixedPoint = options.secondFixedPoint,
        .priority = options.priority,
        .velocitySteps = options.velocitySteps,
        .positionSteps = options.positionSteps,
        .collideConnected = options.collideConnected,
        .enabled = !options.disabled,
    });
    // clang-format on

    made.joints = {options.firstJoint != 0 ? ServiceTypes3D::toJoint(world, options.firstJoint) : Joint(), options.secondJoint != 0 ? ServiceTypes3D::toJoint(world, options.secondJoint) : Joint()};
    made.breakForce = toLimit(options.breakForce);
    made.breakTorque = toLimit(options.breakTorque);
    return made;
}

void Joints3DService::check(const Simulation3DClient::Spring& spring) {
    static_cast<void>(core::ContractEnums::check(spring.mode, "mode of a spring"));
}

void Joints3DService::check(const Simulation3DClient::Motor& motor) {
    static_cast<void>(core::ContractEnums::check(motor.state, "state of a motor"));
    check(motor.spring);
}

void Joints3DService::check(const Simulation3DClient::AxisSettings& settings) {
    static_cast<void>(core::ContractEnums::check(settings.mode, "mode of an axis"));
    check(settings.limitSpring);
    check(settings.motor);
}

} // namespace haylen::physics3d
