// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `b988c61ca98dc4c184e913708d6db19b6932cecf9b9a4189cfc0fde775c5696e`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// The client of the service `haylen.physics2d.Joints2D`, which calls the table of its provider. The joints of the 2D worlds, which plugins add between bodies, such as those that the `body2d` components of nodes built, read and drive. A joint is known by its world and its handle, and one that was removed, that broke or whose body is gone fails with `stale`. A number, a vector or a motor that the type of the joint lacks fails with `invalid` and a sentence that names the types that have it.
class Joints2DClient final {
  public:
    // A new joint, in which every field but the type and the first body may stay zero. The points and the axis are in world space as the bodies stand when the joint is made, and its angles and positions count from there.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_JOINTS2D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.Joints2D.Options";

        Simulation2DClient::JointType type{};
        HaylenHandle first{};
        HaylenHandle second{};
        haylen::math::Vec2 point{};
        haylen::math::Vec2 secondPoint{};
        bool hasSecondPoint{};
        haylen::math::Vec2 axis{};
        bool hasLimits{};
        float lower{};
        float upper{};
        bool hasMotor{};
        Simulation2DClient::Motor motor{};
        Simulation2DClient::Spring spring{};
        float friction{};
        float restLength{};
        bool collideConnected{};
        bool disabled{};
        float breakForce{};
        float breakTorque{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DJoints2DOptions toC(const Options& value) noexcept {
            HaylenPhysics2DJoints2DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.type = static_cast<std::uint32_t>(value.type);
            result.first = value.first;
            result.second = value.second;
            result.point = haylen::core::ContractValues::toC(value.point);
            result.secondPoint = haylen::core::ContractValues::toC(value.secondPoint);
            result.hasSecondPoint = value.hasSecondPoint;
            result.axis = haylen::core::ContractValues::toC(value.axis);
            result.hasLimits = value.hasLimits;
            result.lower = value.lower;
            result.upper = value.upper;
            result.hasMotor = value.hasMotor;
            result.motor = Simulation2DClient::Motor::toC(value.motor);
            result.spring = Simulation2DClient::Spring::toC(value.spring);
            result.friction = value.friction;
            result.restLength = value.restLength;
            result.collideConnected = value.collideConnected;
            result.disabled = value.disabled;
            result.breakForce = value.breakForce;
            result.breakTorque = value.breakTorque;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenPhysics2DJoints2DOptions& value) noexcept {
            Options result;
            result.type = static_cast<Simulation2DClient::JointType>(value.type);
            result.first = value.first;
            result.second = value.second;
            result.point = haylen::core::ContractValues::fromC(value.point);
            result.secondPoint = haylen::core::ContractValues::fromC(value.secondPoint);
            result.hasSecondPoint = value.hasSecondPoint;
            result.axis = haylen::core::ContractValues::fromC(value.axis);
            result.hasLimits = value.hasLimits;
            result.lower = value.lower;
            result.upper = value.upper;
            result.hasMotor = value.hasMotor;
            result.motor = Simulation2DClient::Motor::fromC(value.motor);
            result.spring = Simulation2DClient::Spring::fromC(value.spring);
            result.friction = value.friction;
            result.restLength = value.restLength;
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
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_JOINTS2D_BREAK_LIMITS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.Joints2D.BreakLimits";

        float force{};
        float torque{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DJoints2DBreakLimits toC(const BreakLimits& value) noexcept {
            HaylenPhysics2DJoints2DBreakLimits result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.force = value.force;
            result.torque = value.torque;
            return result;
        }
        [[nodiscard]] static BreakLimits fromC(const HaylenPhysics2DJoints2DBreakLimits& value) noexcept {
            BreakLimits result;
            result.force = value.force;
            result.torque = value.torque;
            result.next = value.header.next;
            return result;
        }
    };

    // A joint with its world.
    struct JointOfWorld {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_JOINTS2D_JOINT_OF_WORLD_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.Joints2D.JointOfWorld";

        HaylenHandle world{};
        HaylenHandle joint{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DJoints2DJointOfWorld toC(const JointOfWorld& value) noexcept {
            HaylenPhysics2DJoints2DJointOfWorld result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.world = value.world;
            result.joint = value.joint;
            return result;
        }
        [[nodiscard]] static JointOfWorld fromC(const HaylenPhysics2DJoints2DJointOfWorld& value) noexcept {
            JointOfWorld result;
            result.world = value.world;
            result.joint = value.joint;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.physics2d.Joints2D";

    Joints2DClient() = default;
    explicit Joints2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics2DJoints2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(HaylenHandle world, HaylenOwner owner, const Joints2DClient::Options& options) const {
        const HaylenPhysics2DJoints2DOptions optionsValue = Joints2DClient::Options::toC(options);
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

    [[nodiscard]] Simulation2DClient::JointType getType(HaylenHandle world, HaylenHandle joint) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getType(self, world, joint, &result, failure.getError());
        failure.check(code, kName, "getType");
        return static_cast<Simulation2DClient::JointType>(result);
    }

    [[nodiscard]] Simulation2DClient::JointBodies getBodies(HaylenHandle world, HaylenHandle joint) const {
        HaylenPhysics2DSimulation2DJointBodies result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getBodies(self, world, joint, &result, failure.getError());
        failure.check(code, kName, "getBodies");
        return Simulation2DClient::JointBodies::fromC(result);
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

    [[nodiscard]] Simulation2DClient::Load getLoad(HaylenHandle world, HaylenHandle joint) const {
        HaylenPhysics2DSimulation2DLoad result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getLoad(self, world, joint, &result, failure.getError());
        failure.check(code, kName, "getLoad");
        return Simulation2DClient::Load::fromC(result);
    }

    [[nodiscard]] Joints2DClient::BreakLimits getBreakLimits(HaylenHandle world, HaylenHandle joint) const {
        HaylenPhysics2DJoints2DBreakLimits result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getBreakLimits(self, world, joint, &result, failure.getError());
        failure.check(code, kName, "getBreakLimits");
        return Joints2DClient::BreakLimits::fromC(result);
    }

    void setBreakLimits(HaylenHandle world, HaylenHandle joint, const Joints2DClient::BreakLimits& limits) const {
        const HaylenPhysics2DJoints2DBreakLimits limitsValue = Joints2DClient::BreakLimits::toC(limits);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setBreakLimits(self, world, joint, &limitsValue, failure.getError());
        failure.check(code, kName, "setBreakLimits");
    }

    [[nodiscard]] float getValue(HaylenHandle world, HaylenHandle joint, Simulation2DClient::JointValue which) const {
        float result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getValue(self, world, joint, static_cast<std::uint32_t>(which), &result, failure.getError());
        failure.check(code, kName, "getValue");
        return result;
    }

    void setValue(HaylenHandle world, HaylenHandle joint, Simulation2DClient::JointValue which, float value) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setValue(self, world, joint, static_cast<std::uint32_t>(which), value, failure.getError());
        failure.check(code, kName, "setValue");
    }

    [[nodiscard]] haylen::math::Vec2 getVector(HaylenHandle world, HaylenHandle joint, Simulation2DClient::JointVector which) const {
        HaylenVec2 result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getVector(self, world, joint, static_cast<std::uint32_t>(which), &result, failure.getError());
        failure.check(code, kName, "getVector");
        return haylen::core::ContractValues::fromC(result);
    }

    void setVector(HaylenHandle world, HaylenHandle joint, Simulation2DClient::JointVector which, haylen::math::Vec2 value) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setVector(self, world, joint, static_cast<std::uint32_t>(which), haylen::core::ContractValues::toC(value), failure.getError());
        failure.check(code, kName, "setVector");
    }

    void setLimits(HaylenHandle world, HaylenHandle joint, float lower, float upper) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setLimits(self, world, joint, lower, upper, failure.getError());
        failure.check(code, kName, "setLimits");
    }

    [[nodiscard]] Simulation2DClient::Motor getMotor(HaylenHandle world, HaylenHandle joint) const {
        HaylenPhysics2DSimulation2DMotor result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getMotor(self, world, joint, &result, failure.getError());
        failure.check(code, kName, "getMotor");
        return Simulation2DClient::Motor::fromC(result);
    }

    void setMotor(HaylenHandle world, HaylenHandle joint, const Simulation2DClient::Motor& motor) const {
        const HaylenPhysics2DSimulation2DMotor motorValue = Simulation2DClient::Motor::toC(motor);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setMotor(self, world, joint, &motorValue, failure.getError());
        failure.check(code, kName, "setMotor");
    }

    [[nodiscard]] Simulation2DClient::Spring getSpring(HaylenHandle world, HaylenHandle joint) const {
        HaylenPhysics2DSimulation2DSpring result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getSpring(self, world, joint, &result, failure.getError());
        failure.check(code, kName, "getSpring");
        return Simulation2DClient::Spring::fromC(result);
    }

    void setSpring(HaylenHandle world, HaylenHandle joint, const Simulation2DClient::Spring& spring) const {
        const HaylenPhysics2DSimulation2DSpring springValue = Simulation2DClient::Spring::toC(spring);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setSpring(self, world, joint, &springValue, failure.getError());
        failure.check(code, kName, "setSpring");
    }

    [[nodiscard]] Simulation2DClient::Spring getConstraintSpring(HaylenHandle world, HaylenHandle joint) const {
        HaylenPhysics2DSimulation2DSpring result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getConstraintSpring(self, world, joint, &result, failure.getError());
        failure.check(code, kName, "getConstraintSpring");
        return Simulation2DClient::Spring::fromC(result);
    }

    void setConstraintSpring(HaylenHandle world, HaylenHandle joint, const Simulation2DClient::Spring& spring) const {
        const HaylenPhysics2DSimulation2DSpring springValue = Simulation2DClient::Spring::toC(spring);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setConstraintSpring(self, world, joint, &springValue, failure.getError());
        failure.check(code, kName, "setConstraintSpring");
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle world, HaylenHandle joint) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, world, joint, &result, failure.getError());
        failure.check(code, kName, "getInstance");
        return result;
    }

    [[nodiscard]] Joints2DClient::JointOfWorld fromInstance(HaylenInstance instance) const {
        HaylenPhysics2DJoints2DJointOfWorld result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fromInstance(self, instance, &result, failure.getError());
        failure.check(code, kName, "fromInstance");
        return Joints2DClient::JointOfWorld::fromC(result);
    }

  private:
    const HaylenPhysics2DJoints2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics2d
