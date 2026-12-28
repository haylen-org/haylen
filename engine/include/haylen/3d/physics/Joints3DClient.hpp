// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `1439538920c0868e6849c70d3c5a1992d57d530da6889c52102622dd034008b4`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/physics/Simulation3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// The client of the service `haylen.physics3d.Joints3D`, which calls the table of its provider. The joints of the 3D worlds, which plugins add between bodies, such as those that the `body3d` components of nodes built, read and drive. A joint is known by its world and its handle, and one that was removed, that broke or whose body is gone fails with `stale`. A number, a motor or an axis that the type of the joint lacks fails with `invalid` and a sentence that names the types that have it.
class Joints3DClient final {
  public:
    // A new joint, whose type reads the fields that it has, while the others may stay zero. The points and the axes are in world space as the bodies stand when the joint is made, and its angles and positions count from there.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_JOINTS3D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Joints3D.Options";

        Simulation3DClient::JointType type{};
        HaylenHandle first{};
        HaylenHandle second{};
        haylen::math::Vec3 point{};
        haylen::math::Vec3 secondPoint{};
        bool hasSecondPoint{};
        haylen::math::Vec3 axis{};
        haylen::math::Vec3 normal{};
        haylen::math::Vec3 secondAxis{};
        bool hasLimits{};
        float lower{};
        float upper{};
        Simulation3DClient::Spring limitSpring{};
        float friction{};
        float halfConeAngle{};
        float planeHalfConeAngle{};
        Simulation3DClient::Motor motor{};
        Simulation3DClient::Motor swingMotor{};
        haylen::math::Quat targetRotation{};
        haylen::math::Vec3 targetAngularVelocity{};
        std::span<const HaylenPhysics3DSimulation3DAxisSettings> axes{};
        bool hasPath{};
        Simulation3DClient::Spline path{};
        Simulation3DClient::PathRotation pathRotation{};
        float pathFraction{};
        float ratio{};
        HaylenHandle firstJoint{};
        HaylenHandle secondJoint{};
        haylen::math::Vec3 fixedPoint{};
        haylen::math::Vec3 secondFixedPoint{};
        std::int32_t priority{};
        std::int32_t velocitySteps{};
        std::int32_t positionSteps{};
        bool collideConnected{};
        bool disabled{};
        float breakForce{};
        float breakTorque{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DJoints3DOptions toC(const Options& value) noexcept {
            HaylenPhysics3DJoints3DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.type = static_cast<std::uint32_t>(value.type);
            result.first = value.first;
            result.second = value.second;
            result.point = haylen::core::ContractValues::toC(value.point);
            result.secondPoint = haylen::core::ContractValues::toC(value.secondPoint);
            result.hasSecondPoint = value.hasSecondPoint;
            result.axis = haylen::core::ContractValues::toC(value.axis);
            result.normal = haylen::core::ContractValues::toC(value.normal);
            result.secondAxis = haylen::core::ContractValues::toC(value.secondAxis);
            result.hasLimits = value.hasLimits;
            result.lower = value.lower;
            result.upper = value.upper;
            result.limitSpring = Simulation3DClient::Spring::toC(value.limitSpring);
            result.friction = value.friction;
            result.halfConeAngle = value.halfConeAngle;
            result.planeHalfConeAngle = value.planeHalfConeAngle;
            result.motor = Simulation3DClient::Motor::toC(value.motor);
            result.swingMotor = Simulation3DClient::Motor::toC(value.swingMotor);
            result.targetRotation = haylen::core::ContractValues::toC(value.targetRotation);
            result.targetAngularVelocity = haylen::core::ContractValues::toC(value.targetAngularVelocity);
            result.axes = value.axes.data();
            result.axesCount = value.axes.size();
            result.hasPath = value.hasPath;
            result.path = Simulation3DClient::Spline::toC(value.path);
            result.pathRotation = static_cast<std::uint32_t>(value.pathRotation);
            result.pathFraction = value.pathFraction;
            result.ratio = value.ratio;
            result.firstJoint = value.firstJoint;
            result.secondJoint = value.secondJoint;
            result.fixedPoint = haylen::core::ContractValues::toC(value.fixedPoint);
            result.secondFixedPoint = haylen::core::ContractValues::toC(value.secondFixedPoint);
            result.priority = value.priority;
            result.velocitySteps = value.velocitySteps;
            result.positionSteps = value.positionSteps;
            result.collideConnected = value.collideConnected;
            result.disabled = value.disabled;
            result.breakForce = value.breakForce;
            result.breakTorque = value.breakTorque;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenPhysics3DJoints3DOptions& value) noexcept {
            Options result;
            result.type = static_cast<Simulation3DClient::JointType>(value.type);
            result.first = value.first;
            result.second = value.second;
            result.point = haylen::core::ContractValues::fromC(value.point);
            result.secondPoint = haylen::core::ContractValues::fromC(value.secondPoint);
            result.hasSecondPoint = value.hasSecondPoint;
            result.axis = haylen::core::ContractValues::fromC(value.axis);
            result.normal = haylen::core::ContractValues::fromC(value.normal);
            result.secondAxis = haylen::core::ContractValues::fromC(value.secondAxis);
            result.hasLimits = value.hasLimits;
            result.lower = value.lower;
            result.upper = value.upper;
            result.limitSpring = Simulation3DClient::Spring::fromC(value.limitSpring);
            result.friction = value.friction;
            result.halfConeAngle = value.halfConeAngle;
            result.planeHalfConeAngle = value.planeHalfConeAngle;
            result.motor = Simulation3DClient::Motor::fromC(value.motor);
            result.swingMotor = Simulation3DClient::Motor::fromC(value.swingMotor);
            result.targetRotation = haylen::core::ContractValues::fromC(value.targetRotation);
            result.targetAngularVelocity = haylen::core::ContractValues::fromC(value.targetAngularVelocity);
            result.axes = value.axesCount == 0 ? std::span<const HaylenPhysics3DSimulation3DAxisSettings>() : std::span<const HaylenPhysics3DSimulation3DAxisSettings>(value.axes, value.axesCount);
            result.hasPath = value.hasPath;
            result.path = Simulation3DClient::Spline::fromC(value.path);
            result.pathRotation = static_cast<Simulation3DClient::PathRotation>(value.pathRotation);
            result.pathFraction = value.pathFraction;
            result.ratio = value.ratio;
            result.firstJoint = value.firstJoint;
            result.secondJoint = value.secondJoint;
            result.fixedPoint = haylen::core::ContractValues::fromC(value.fixedPoint);
            result.secondFixedPoint = haylen::core::ContractValues::fromC(value.secondFixedPoint);
            result.priority = value.priority;
            result.velocitySteps = value.velocitySteps;
            result.positionSteps = value.positionSteps;
            result.collideConnected = value.collideConnected;
            result.disabled = value.disabled;
            result.breakForce = value.breakForce;
            result.breakTorque = value.breakTorque;
            result.next = value.header.next;
            return result;
        }
    };

    // What breaks a joint.
    struct BreakLimits {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_JOINTS3D_BREAK_LIMITS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Joints3D.BreakLimits";

        float force{};
        float torque{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DJoints3DBreakLimits toC(const BreakLimits& value) noexcept {
            HaylenPhysics3DJoints3DBreakLimits result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.force = value.force;
            result.torque = value.torque;
            return result;
        }
        [[nodiscard]] static BreakLimits fromC(const HaylenPhysics3DJoints3DBreakLimits& value) noexcept {
            BreakLimits result;
            result.force = value.force;
            result.torque = value.torque;
            result.next = value.header.next;
            return result;
        }
    };

    // A joint with its world.
    struct JointOfWorld {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_JOINTS3D_JOINT_OF_WORLD_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Joints3D.JointOfWorld";

        HaylenHandle world{};
        HaylenHandle joint{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DJoints3DJointOfWorld toC(const JointOfWorld& value) noexcept {
            HaylenPhysics3DJoints3DJointOfWorld result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.world = value.world;
            result.joint = value.joint;
            return result;
        }
        [[nodiscard]] static JointOfWorld fromC(const HaylenPhysics3DJoints3DJointOfWorld& value) noexcept {
            JointOfWorld result;
            result.world = value.world;
            result.joint = value.joint;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.physics3d.Joints3D";

    Joints3DClient() = default;
    explicit Joints3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics3DJoints3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(HaylenHandle world, HaylenOwner owner, const Joints3DClient::Options& options) const {
        const HaylenPhysics3DJoints3DOptions optionsValue = Joints3DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, world, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle world, HaylenHandle joint) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, world, joint, failure.getError());
        failure.check(code, kName, "remove");
    }

    void listJoints(HaylenHandle world, HaylenHandle body, HaylenSink joints) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listJoints(self, world, body, joints, failure.getError());
        failure.check(code, kName, "listJoints");
    }

    [[nodiscard]] Simulation3DClient::JointType getType(HaylenHandle world, HaylenHandle joint) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getType(self, world, joint, &result, failure.getError());
        failure.check(code, kName, "getType");
        return static_cast<Simulation3DClient::JointType>(result);
    }

    [[nodiscard]] Simulation3DClient::JointBodies getBodies(HaylenHandle world, HaylenHandle joint) const {
        HaylenPhysics3DSimulation3DJointBodies result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getBodies(self, world, joint, &result, failure.getError());
        failure.check(code, kName, "getBodies");
        return Simulation3DClient::JointBodies::fromC(result);
    }

    [[nodiscard]] bool isEnabled(HaylenHandle world, HaylenHandle joint) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->isEnabled(self, world, joint, &result, failure.getError());
        failure.check(code, kName, "isEnabled");
        return result;
    }

    void enable(HaylenHandle world, HaylenHandle joint) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->enable(self, world, joint, failure.getError());
        failure.check(code, kName, "enable");
    }

    void disable(HaylenHandle world, HaylenHandle joint) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->disable(self, world, joint, failure.getError());
        failure.check(code, kName, "disable");
    }

    [[nodiscard]] std::int32_t getPriority(HaylenHandle world, HaylenHandle joint) const {
        int32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getPriority(self, world, joint, &result, failure.getError());
        failure.check(code, kName, "getPriority");
        return result;
    }

    void setPriority(HaylenHandle world, HaylenHandle joint, std::int32_t priority) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setPriority(self, world, joint, priority, failure.getError());
        failure.check(code, kName, "setPriority");
    }

    [[nodiscard]] Simulation3DClient::Load getLoad(HaylenHandle world, HaylenHandle joint) const {
        HaylenPhysics3DSimulation3DLoad result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getLoad(self, world, joint, &result, failure.getError());
        failure.check(code, kName, "getLoad");
        return Simulation3DClient::Load::fromC(result);
    }

    [[nodiscard]] Joints3DClient::BreakLimits getBreakLimits(HaylenHandle world, HaylenHandle joint) const {
        HaylenPhysics3DJoints3DBreakLimits result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getBreakLimits(self, world, joint, &result, failure.getError());
        failure.check(code, kName, "getBreakLimits");
        return Joints3DClient::BreakLimits::fromC(result);
    }

    void setBreakLimits(HaylenHandle world, HaylenHandle joint, const Joints3DClient::BreakLimits& limits) const {
        const HaylenPhysics3DJoints3DBreakLimits limitsValue = Joints3DClient::BreakLimits::toC(limits);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setBreakLimits(self, world, joint, &limitsValue, failure.getError());
        failure.check(code, kName, "setBreakLimits");
    }

    [[nodiscard]] float getValue(HaylenHandle world, HaylenHandle joint, Simulation3DClient::JointValue which) const {
        float result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getValue(self, world, joint, static_cast<std::uint32_t>(which), &result, failure.getError());
        failure.check(code, kName, "getValue");
        return result;
    }

    void setValue(HaylenHandle world, HaylenHandle joint, Simulation3DClient::JointValue which, float value) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setValue(self, world, joint, static_cast<std::uint32_t>(which), value, failure.getError());
        failure.check(code, kName, "setValue");
    }

    void setLimits(HaylenHandle world, HaylenHandle joint, float lower, float upper) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setLimits(self, world, joint, lower, upper, failure.getError());
        failure.check(code, kName, "setLimits");
    }

    [[nodiscard]] Simulation3DClient::Spring getLimitSpring(HaylenHandle world, HaylenHandle joint) const {
        HaylenPhysics3DSimulation3DSpring result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getLimitSpring(self, world, joint, &result, failure.getError());
        failure.check(code, kName, "getLimitSpring");
        return Simulation3DClient::Spring::fromC(result);
    }

    void setLimitSpring(HaylenHandle world, HaylenHandle joint, const Simulation3DClient::Spring& spring) const {
        const HaylenPhysics3DSimulation3DSpring springValue = Simulation3DClient::Spring::toC(spring);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setLimitSpring(self, world, joint, &springValue, failure.getError());
        failure.check(code, kName, "setLimitSpring");
    }

    [[nodiscard]] Simulation3DClient::Motor getMotor(HaylenHandle world, HaylenHandle joint, Simulation3DClient::MotorSlot slot) const {
        HaylenPhysics3DSimulation3DMotor result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getMotor(self, world, joint, static_cast<std::uint32_t>(slot), &result, failure.getError());
        failure.check(code, kName, "getMotor");
        return Simulation3DClient::Motor::fromC(result);
    }

    void setMotor(HaylenHandle world, HaylenHandle joint, Simulation3DClient::MotorSlot slot, const Simulation3DClient::Motor& motor) const {
        const HaylenPhysics3DSimulation3DMotor motorValue = Simulation3DClient::Motor::toC(motor);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setMotor(self, world, joint, static_cast<std::uint32_t>(slot), &motorValue, failure.getError());
        failure.check(code, kName, "setMotor");
    }

    [[nodiscard]] haylen::math::Quat getTargetRotation(HaylenHandle world, HaylenHandle joint) const {
        HaylenQuat result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getTargetRotation(self, world, joint, &result, failure.getError());
        failure.check(code, kName, "getTargetRotation");
        return haylen::core::ContractValues::fromC(result);
    }

    void setTargetRotation(HaylenHandle world, HaylenHandle joint, haylen::math::Quat rotation) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setTargetRotation(self, world, joint, haylen::core::ContractValues::toC(rotation), failure.getError());
        failure.check(code, kName, "setTargetRotation");
    }

    [[nodiscard]] haylen::math::Vec3 getTargetAngularVelocity(HaylenHandle world, HaylenHandle joint) const {
        HaylenVec3 result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getTargetAngularVelocity(self, world, joint, &result, failure.getError());
        failure.check(code, kName, "getTargetAngularVelocity");
        return haylen::core::ContractValues::fromC(result);
    }

    void setTargetAngularVelocity(HaylenHandle world, HaylenHandle joint, haylen::math::Vec3 velocity) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setTargetAngularVelocity(self, world, joint, haylen::core::ContractValues::toC(velocity), failure.getError());
        failure.check(code, kName, "setTargetAngularVelocity");
    }

    [[nodiscard]] Simulation3DClient::AxisSettings getAxis(HaylenHandle world, HaylenHandle joint, Simulation3DClient::JointAxis axis) const {
        HaylenPhysics3DSimulation3DAxisSettings result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getAxis(self, world, joint, static_cast<std::uint32_t>(axis), &result, failure.getError());
        failure.check(code, kName, "getAxis");
        return Simulation3DClient::AxisSettings::fromC(result);
    }

    void setAxis(HaylenHandle world, HaylenHandle joint, Simulation3DClient::JointAxis axis, const Simulation3DClient::AxisSettings& settings) const {
        const HaylenPhysics3DSimulation3DAxisSettings settingsValue = Simulation3DClient::AxisSettings::toC(settings);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setAxis(self, world, joint, static_cast<std::uint32_t>(axis), &settingsValue, failure.getError());
        failure.check(code, kName, "setAxis");
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle world, HaylenHandle joint) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, world, joint, &result, failure.getError());
        failure.check(code, kName, "getInstance");
        return result;
    }

    [[nodiscard]] Joints3DClient::JointOfWorld fromInstance(HaylenInstance instance) const {
        HaylenPhysics3DJoints3DJointOfWorld result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fromInstance(self, instance, &result, failure.getError());
        failure.check(code, kName, "fromInstance");
        return Joints3DClient::JointOfWorld::fromC(result);
    }

  private:
    const HaylenPhysics3DJoints3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics3d
