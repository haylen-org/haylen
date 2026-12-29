// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `28e8076b1caeba81d6a6dde1b83140862ac75a04d7772b0ac9ede1d989712821`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/physics/Joints3DClient.hpp"
#include "haylen/3d/physics/Simulation3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// The base of an implementation of `haylen.physics3d.Joints3D`, whose object fills the table of the contract with the functions of the class.
class Joints3DProvider {
  public:
    virtual ~Joints3DProvider() = default;

    Joints3DProvider(const Joints3DProvider&) = delete;
    Joints3DProvider& operator=(const Joints3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Joints3DClient getClient() noexcept {
        return Joints3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Joints3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Joints3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Joints3DClient getInner() const noexcept {
        return Joints3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(HaylenHandle world, HaylenOwner owner, const Joints3DClient::Options& options) = 0;
    virtual void remove(HaylenHandle world, HaylenHandle joint) = 0;
    virtual void listJoints(HaylenHandle world, HaylenHandle body, HaylenSink joints) = 0;
    [[nodiscard]] virtual Simulation3DClient::JointType getType(HaylenHandle world, HaylenHandle joint) = 0;
    [[nodiscard]] virtual Simulation3DClient::JointBodies getBodies(HaylenHandle world, HaylenHandle joint) = 0;
    [[nodiscard]] virtual bool isEnabled(HaylenHandle world, HaylenHandle joint) = 0;
    virtual void enable(HaylenHandle world, HaylenHandle joint) = 0;
    virtual void disable(HaylenHandle world, HaylenHandle joint) = 0;
    [[nodiscard]] virtual std::int32_t getPriority(HaylenHandle world, HaylenHandle joint) = 0;
    virtual void setPriority(HaylenHandle world, HaylenHandle joint, std::int32_t priority) = 0;
    [[nodiscard]] virtual Simulation3DClient::Load getLoad(HaylenHandle world, HaylenHandle joint) = 0;
    [[nodiscard]] virtual Joints3DClient::BreakLimits getBreakLimits(HaylenHandle world, HaylenHandle joint) = 0;
    virtual void setBreakLimits(HaylenHandle world, HaylenHandle joint, const Joints3DClient::BreakLimits& limits) = 0;
    [[nodiscard]] virtual float getValue(HaylenHandle world, HaylenHandle joint, Simulation3DClient::JointValue which) = 0;
    virtual void setValue(HaylenHandle world, HaylenHandle joint, Simulation3DClient::JointValue which, float value) = 0;
    virtual void setLimits(HaylenHandle world, HaylenHandle joint, float lower, float upper) = 0;
    [[nodiscard]] virtual Simulation3DClient::Spring getLimitSpring(HaylenHandle world, HaylenHandle joint) = 0;
    virtual void setLimitSpring(HaylenHandle world, HaylenHandle joint, const Simulation3DClient::Spring& spring) = 0;
    [[nodiscard]] virtual Simulation3DClient::Motor getMotor(HaylenHandle world, HaylenHandle joint, Simulation3DClient::MotorSlot slot) = 0;
    virtual void setMotor(HaylenHandle world, HaylenHandle joint, Simulation3DClient::MotorSlot slot, const Simulation3DClient::Motor& motor) = 0;
    [[nodiscard]] virtual haylen::math::Quat getTargetRotation(HaylenHandle world, HaylenHandle joint) = 0;
    virtual void setTargetRotation(HaylenHandle world, HaylenHandle joint, haylen::math::Quat rotation) = 0;
    [[nodiscard]] virtual haylen::math::Vec3 getTargetAngularVelocity(HaylenHandle world, HaylenHandle joint) = 0;
    virtual void setTargetAngularVelocity(HaylenHandle world, HaylenHandle joint, haylen::math::Vec3 velocity) = 0;
    [[nodiscard]] virtual Simulation3DClient::AxisSettings getAxis(HaylenHandle world, HaylenHandle joint, Simulation3DClient::JointAxis axis) = 0;
    virtual void setAxis(HaylenHandle world, HaylenHandle joint, Simulation3DClient::JointAxis axis, const Simulation3DClient::AxisSettings& settings) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle world, HaylenHandle joint) = 0;
    [[nodiscard]] virtual Joints3DClient::JointOfWorld fromInstance(HaylenInstance instance) = 0;

  protected:
    Joints3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics3DJoints3DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints3DClient::kName, "add", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS3D_JOINTS3D_OPTIONS_TYPE, "haylen.physics3d.Joints3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Joints3DProvider*>(self)->getKnownChains(), Joints3DClient::kName, "add");
            *result = static_cast<Joints3DProvider*>(self)->add(world, owner, Joints3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle world, HaylenHandle joint, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints3DClient::kName, "remove", {}}, [&] { static_cast<Joints3DProvider*>(self)->remove(world, joint); });
    }

    static HaylenResult listJointsEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenSink joints, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints3DClient::kName, "listJoints", {}}, [&] { static_cast<Joints3DProvider*>(self)->listJoints(world, body, joints); });
    }

    static HaylenResult getTypeEntry(void* self, HaylenHandle world, HaylenHandle joint, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints3DClient::kName, "getType", {}}, [&] { *result = static_cast<std::uint32_t>(static_cast<Joints3DProvider*>(self)->getType(world, joint)); });
    }

    static HaylenResult getBodiesEntry(void* self, HaylenHandle world, HaylenHandle joint, HaylenPhysics3DSimulation3DJointBodies* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints3DClient::kName, "getBodies", {}}, [&] { *result = Simulation3DClient::JointBodies::toC(static_cast<Joints3DProvider*>(self)->getBodies(world, joint)); });
    }

    static HaylenResult isEnabledEntry(void* self, HaylenHandle world, HaylenHandle joint, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints3DClient::kName, "isEnabled", {}}, [&] { *result = static_cast<Joints3DProvider*>(self)->isEnabled(world, joint); });
    }

    static HaylenResult enableEntry(void* self, HaylenHandle world, HaylenHandle joint, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints3DClient::kName, "enable", {}}, [&] { static_cast<Joints3DProvider*>(self)->enable(world, joint); });
    }

    static HaylenResult disableEntry(void* self, HaylenHandle world, HaylenHandle joint, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints3DClient::kName, "disable", {}}, [&] { static_cast<Joints3DProvider*>(self)->disable(world, joint); });
    }

    static HaylenResult getPriorityEntry(void* self, HaylenHandle world, HaylenHandle joint, int32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints3DClient::kName, "getPriority", {}}, [&] { *result = static_cast<Joints3DProvider*>(self)->getPriority(world, joint); });
    }

    static HaylenResult setPriorityEntry(void* self, HaylenHandle world, HaylenHandle joint, int32_t priority, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints3DClient::kName, "setPriority", {}}, [&] { static_cast<Joints3DProvider*>(self)->setPriority(world, joint, priority); });
    }

    static HaylenResult getLoadEntry(void* self, HaylenHandle world, HaylenHandle joint, HaylenPhysics3DSimulation3DLoad* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints3DClient::kName, "getLoad", {}}, [&] { *result = Simulation3DClient::Load::toC(static_cast<Joints3DProvider*>(self)->getLoad(world, joint)); });
    }

    static HaylenResult getBreakLimitsEntry(void* self, HaylenHandle world, HaylenHandle joint, HaylenPhysics3DJoints3DBreakLimits* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints3DClient::kName, "getBreakLimits", {}}, [&] { *result = Joints3DClient::BreakLimits::toC(static_cast<Joints3DProvider*>(self)->getBreakLimits(world, joint)); });
    }

    static HaylenResult setBreakLimitsEntry(void* self, HaylenHandle world, HaylenHandle joint, const HaylenPhysics3DJoints3DBreakLimits* limits, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints3DClient::kName, "setBreakLimits", {{limits == nullptr ? nullptr : &limits->header, HAYLEN_PHYSICS3D_JOINTS3D_BREAK_LIMITS_TYPE, "haylen.physics3d.Joints3D.BreakLimits"}}}, [&] {
            haylen::core::ContractChain::requireKnown(limits->header.next, static_cast<Joints3DProvider*>(self)->getKnownChains(), Joints3DClient::kName, "setBreakLimits");
            static_cast<Joints3DProvider*>(self)->setBreakLimits(world, joint, Joints3DClient::BreakLimits::fromC(*limits));
        });
        // clang-format on
    }

    static HaylenResult getValueEntry(void* self, HaylenHandle world, HaylenHandle joint, uint32_t which, float* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints3DClient::kName, "getValue", {}}, [&] { *result = static_cast<Joints3DProvider*>(self)->getValue(world, joint, static_cast<Simulation3DClient::JointValue>(which)); });
    }

    static HaylenResult setValueEntry(void* self, HaylenHandle world, HaylenHandle joint, uint32_t which, float value, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints3DClient::kName, "setValue", {}}, [&] { static_cast<Joints3DProvider*>(self)->setValue(world, joint, static_cast<Simulation3DClient::JointValue>(which), value); });
    }

    static HaylenResult setLimitsEntry(void* self, HaylenHandle world, HaylenHandle joint, float lower, float upper, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints3DClient::kName, "setLimits", {}}, [&] { static_cast<Joints3DProvider*>(self)->setLimits(world, joint, lower, upper); });
    }

    static HaylenResult getLimitSpringEntry(void* self, HaylenHandle world, HaylenHandle joint, HaylenPhysics3DSimulation3DSpring* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints3DClient::kName, "getLimitSpring", {}}, [&] { *result = Simulation3DClient::Spring::toC(static_cast<Joints3DProvider*>(self)->getLimitSpring(world, joint)); });
    }

    static HaylenResult setLimitSpringEntry(void* self, HaylenHandle world, HaylenHandle joint, const HaylenPhysics3DSimulation3DSpring* spring, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints3DClient::kName, "setLimitSpring", {{spring == nullptr ? nullptr : &spring->header, HAYLEN_PHYSICS3D_SIMULATION3D_SPRING_TYPE, "haylen.physics3d.Simulation3D.Spring"}}}, [&] {
            haylen::core::ContractChain::requireKnown(spring->header.next, static_cast<Joints3DProvider*>(self)->getKnownChains(), Joints3DClient::kName, "setLimitSpring");
            static_cast<Joints3DProvider*>(self)->setLimitSpring(world, joint, Simulation3DClient::Spring::fromC(*spring));
        });
        // clang-format on
    }

    static HaylenResult getMotorEntry(void* self, HaylenHandle world, HaylenHandle joint, uint32_t slot, HaylenPhysics3DSimulation3DMotor* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints3DClient::kName, "getMotor", {}}, [&] { *result = Simulation3DClient::Motor::toC(static_cast<Joints3DProvider*>(self)->getMotor(world, joint, static_cast<Simulation3DClient::MotorSlot>(slot))); });
    }

    static HaylenResult setMotorEntry(void* self, HaylenHandle world, HaylenHandle joint, uint32_t slot, const HaylenPhysics3DSimulation3DMotor* motor, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints3DClient::kName, "setMotor", {{motor == nullptr ? nullptr : &motor->header, HAYLEN_PHYSICS3D_SIMULATION3D_MOTOR_TYPE, "haylen.physics3d.Simulation3D.Motor"}}}, [&] {
            haylen::core::ContractChain::requireKnown(motor->header.next, static_cast<Joints3DProvider*>(self)->getKnownChains(), Joints3DClient::kName, "setMotor");
            static_cast<Joints3DProvider*>(self)->setMotor(world, joint, static_cast<Simulation3DClient::MotorSlot>(slot), Simulation3DClient::Motor::fromC(*motor));
        });
        // clang-format on
    }

    static HaylenResult getTargetRotationEntry(void* self, HaylenHandle world, HaylenHandle joint, HaylenQuat* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints3DClient::kName, "getTargetRotation", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<Joints3DProvider*>(self)->getTargetRotation(world, joint)); });
    }

    static HaylenResult setTargetRotationEntry(void* self, HaylenHandle world, HaylenHandle joint, HaylenQuat rotation, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints3DClient::kName, "setTargetRotation", {}}, [&] { static_cast<Joints3DProvider*>(self)->setTargetRotation(world, joint, haylen::core::ContractValues::fromC(rotation)); });
    }

    static HaylenResult getTargetAngularVelocityEntry(void* self, HaylenHandle world, HaylenHandle joint, HaylenVec3* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints3DClient::kName, "getTargetAngularVelocity", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<Joints3DProvider*>(self)->getTargetAngularVelocity(world, joint)); });
    }

    static HaylenResult setTargetAngularVelocityEntry(void* self, HaylenHandle world, HaylenHandle joint, HaylenVec3 velocity, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints3DClient::kName, "setTargetAngularVelocity", {}}, [&] { static_cast<Joints3DProvider*>(self)->setTargetAngularVelocity(world, joint, haylen::core::ContractValues::fromC(velocity)); });
    }

    static HaylenResult getAxisEntry(void* self, HaylenHandle world, HaylenHandle joint, uint32_t axis, HaylenPhysics3DSimulation3DAxisSettings* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints3DClient::kName, "getAxis", {}}, [&] { *result = Simulation3DClient::AxisSettings::toC(static_cast<Joints3DProvider*>(self)->getAxis(world, joint, static_cast<Simulation3DClient::JointAxis>(axis))); });
    }

    static HaylenResult setAxisEntry(void* self, HaylenHandle world, HaylenHandle joint, uint32_t axis, const HaylenPhysics3DSimulation3DAxisSettings* settings, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints3DClient::kName, "setAxis", {{settings == nullptr ? nullptr : &settings->header, HAYLEN_PHYSICS3D_SIMULATION3D_AXIS_SETTINGS_TYPE, "haylen.physics3d.Simulation3D.AxisSettings"}}}, [&] {
            haylen::core::ContractChain::requireKnown(settings->header.next, static_cast<Joints3DProvider*>(self)->getKnownChains(), Joints3DClient::kName, "setAxis");
            static_cast<Joints3DProvider*>(self)->setAxis(world, joint, static_cast<Simulation3DClient::JointAxis>(axis), Simulation3DClient::AxisSettings::fromC(*settings));
        });
        // clang-format on
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle world, HaylenHandle joint, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints3DClient::kName, "getInstance", {}}, [&] { *result = static_cast<Joints3DProvider*>(self)->getInstance(world, joint); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenPhysics3DJoints3DJointOfWorld* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints3DClient::kName, "fromInstance", {}}, [&] { *result = Joints3DClient::JointOfWorld::toC(static_cast<Joints3DProvider*>(self)->fromInstance(instance)); });
    }

    [[nodiscard]] static const HaylenPhysics3DJoints3DTable& getTable() noexcept {
        static constexpr HaylenPhysics3DJoints3DTable table{.add = &Joints3DProvider::addEntry, .remove = &Joints3DProvider::removeEntry, .listJoints = &Joints3DProvider::listJointsEntry, .getType = &Joints3DProvider::getTypeEntry, .getBodies = &Joints3DProvider::getBodiesEntry, .isEnabled = &Joints3DProvider::isEnabledEntry, .enable = &Joints3DProvider::enableEntry, .disable = &Joints3DProvider::disableEntry, .getPriority = &Joints3DProvider::getPriorityEntry, .setPriority = &Joints3DProvider::setPriorityEntry, .getLoad = &Joints3DProvider::getLoadEntry, .getBreakLimits = &Joints3DProvider::getBreakLimitsEntry, .setBreakLimits = &Joints3DProvider::setBreakLimitsEntry, .getValue = &Joints3DProvider::getValueEntry, .setValue = &Joints3DProvider::setValueEntry, .setLimits = &Joints3DProvider::setLimitsEntry, .getLimitSpring = &Joints3DProvider::getLimitSpringEntry, .setLimitSpring = &Joints3DProvider::setLimitSpringEntry, .getMotor = &Joints3DProvider::getMotorEntry, .setMotor = &Joints3DProvider::setMotorEntry, .getTargetRotation = &Joints3DProvider::getTargetRotationEntry, .setTargetRotation = &Joints3DProvider::setTargetRotationEntry, .getTargetAngularVelocity = &Joints3DProvider::getTargetAngularVelocityEntry, .setTargetAngularVelocity = &Joints3DProvider::setTargetAngularVelocityEntry, .getAxis = &Joints3DProvider::getAxisEntry, .setAxis = &Joints3DProvider::setAxisEntry, .getInstance = &Joints3DProvider::getInstanceEntry, .fromInstance = &Joints3DProvider::fromInstanceEntry};
        return table;
    }
};

} // namespace haylen::physics3d
