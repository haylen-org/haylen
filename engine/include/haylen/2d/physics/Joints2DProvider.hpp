// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `815b68bb44efb8fa47cc9210fe4a162fea508f4047cdca8291e713e38d3e280d`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/2d/physics/Joints2DClient.hpp"
#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// The base of an implementation of `haylen.physics2d.Joints2D`, whose object fills the table of the contract with the functions of the class.
class Joints2DProvider {
  public:
    virtual ~Joints2DProvider() = default;

    Joints2DProvider(const Joints2DProvider&) = delete;
    Joints2DProvider& operator=(const Joints2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Joints2DClient getClient() noexcept {
        return Joints2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Joints2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Joints2DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Joints2DClient getInner() const noexcept {
        return Joints2DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(HaylenHandle world, HaylenOwner owner, const Joints2DClient::Options& options) = 0;
    virtual void remove(HaylenHandle world, HaylenHandle joint) = 0;
    virtual void listJoints(HaylenHandle world, HaylenHandle body, HaylenSink joints) = 0;
    [[nodiscard]] virtual Simulation2DClient::JointType getType(HaylenHandle world, HaylenHandle joint) = 0;
    [[nodiscard]] virtual Simulation2DClient::JointBodies getBodies(HaylenHandle world, HaylenHandle joint) = 0;
    [[nodiscard]] virtual bool isEnabled(HaylenHandle world, HaylenHandle joint) = 0;
    virtual void enable(HaylenHandle world, HaylenHandle joint) = 0;
    virtual void disable(HaylenHandle world, HaylenHandle joint) = 0;
    [[nodiscard]] virtual Simulation2DClient::Load getLoad(HaylenHandle world, HaylenHandle joint) = 0;
    [[nodiscard]] virtual Joints2DClient::BreakLimits getBreakLimits(HaylenHandle world, HaylenHandle joint) = 0;
    virtual void setBreakLimits(HaylenHandle world, HaylenHandle joint, const Joints2DClient::BreakLimits& limits) = 0;
    [[nodiscard]] virtual float getValue(HaylenHandle world, HaylenHandle joint, Simulation2DClient::JointValue which) = 0;
    virtual void setValue(HaylenHandle world, HaylenHandle joint, Simulation2DClient::JointValue which, float value) = 0;
    [[nodiscard]] virtual haylen::math::Vec2 getVector(HaylenHandle world, HaylenHandle joint, Simulation2DClient::JointVector which) = 0;
    virtual void setVector(HaylenHandle world, HaylenHandle joint, Simulation2DClient::JointVector which, haylen::math::Vec2 value) = 0;
    virtual void setLimits(HaylenHandle world, HaylenHandle joint, float lower, float upper) = 0;
    [[nodiscard]] virtual Simulation2DClient::Motor getMotor(HaylenHandle world, HaylenHandle joint) = 0;
    virtual void setMotor(HaylenHandle world, HaylenHandle joint, const Simulation2DClient::Motor& motor) = 0;
    [[nodiscard]] virtual Simulation2DClient::Spring getSpring(HaylenHandle world, HaylenHandle joint) = 0;
    virtual void setSpring(HaylenHandle world, HaylenHandle joint, const Simulation2DClient::Spring& spring) = 0;
    [[nodiscard]] virtual Simulation2DClient::Spring getConstraintSpring(HaylenHandle world, HaylenHandle joint) = 0;
    virtual void setConstraintSpring(HaylenHandle world, HaylenHandle joint, const Simulation2DClient::Spring& spring) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle world, HaylenHandle joint) = 0;
    [[nodiscard]] virtual Joints2DClient::JointOfWorld fromInstance(HaylenInstance instance) = 0;

  protected:
    Joints2DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics2DJoints2DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints2DClient::kName, "add", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS2D_JOINTS2D_OPTIONS_TYPE, "haylen.physics2d.Joints2D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Joints2DProvider*>(self)->getKnownChains(), Joints2DClient::kName, "add");
            *result = static_cast<Joints2DProvider*>(self)->add(world, owner, Joints2DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle world, HaylenHandle joint, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints2DClient::kName, "remove", {}}, [&] { static_cast<Joints2DProvider*>(self)->remove(world, joint); });
    }

    static HaylenResult listJointsEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenSink joints, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints2DClient::kName, "listJoints", {}}, [&] { static_cast<Joints2DProvider*>(self)->listJoints(world, body, joints); });
    }

    static HaylenResult getTypeEntry(void* self, HaylenHandle world, HaylenHandle joint, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints2DClient::kName, "getType", {}}, [&] { *result = static_cast<std::uint32_t>(static_cast<Joints2DProvider*>(self)->getType(world, joint)); });
    }

    static HaylenResult getBodiesEntry(void* self, HaylenHandle world, HaylenHandle joint, HaylenPhysics2DSimulation2DJointBodies* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints2DClient::kName, "getBodies", {}}, [&] { *result = Simulation2DClient::JointBodies::toC(static_cast<Joints2DProvider*>(self)->getBodies(world, joint)); });
    }

    static HaylenResult isEnabledEntry(void* self, HaylenHandle world, HaylenHandle joint, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints2DClient::kName, "isEnabled", {}}, [&] { *result = static_cast<Joints2DProvider*>(self)->isEnabled(world, joint); });
    }

    static HaylenResult enableEntry(void* self, HaylenHandle world, HaylenHandle joint, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints2DClient::kName, "enable", {}}, [&] { static_cast<Joints2DProvider*>(self)->enable(world, joint); });
    }

    static HaylenResult disableEntry(void* self, HaylenHandle world, HaylenHandle joint, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints2DClient::kName, "disable", {}}, [&] { static_cast<Joints2DProvider*>(self)->disable(world, joint); });
    }

    static HaylenResult getLoadEntry(void* self, HaylenHandle world, HaylenHandle joint, HaylenPhysics2DSimulation2DLoad* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints2DClient::kName, "getLoad", {}}, [&] { *result = Simulation2DClient::Load::toC(static_cast<Joints2DProvider*>(self)->getLoad(world, joint)); });
    }

    static HaylenResult getBreakLimitsEntry(void* self, HaylenHandle world, HaylenHandle joint, HaylenPhysics2DJoints2DBreakLimits* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints2DClient::kName, "getBreakLimits", {}}, [&] { *result = Joints2DClient::BreakLimits::toC(static_cast<Joints2DProvider*>(self)->getBreakLimits(world, joint)); });
    }

    static HaylenResult setBreakLimitsEntry(void* self, HaylenHandle world, HaylenHandle joint, const HaylenPhysics2DJoints2DBreakLimits* limits, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints2DClient::kName, "setBreakLimits", {{limits == nullptr ? nullptr : &limits->header, HAYLEN_PHYSICS2D_JOINTS2D_BREAK_LIMITS_TYPE, "haylen.physics2d.Joints2D.BreakLimits"}}}, [&] {
            haylen::core::ContractChain::requireKnown(limits->header.next, static_cast<Joints2DProvider*>(self)->getKnownChains(), Joints2DClient::kName, "setBreakLimits");
            static_cast<Joints2DProvider*>(self)->setBreakLimits(world, joint, Joints2DClient::BreakLimits::fromC(*limits));
        });
        // clang-format on
    }

    static HaylenResult getValueEntry(void* self, HaylenHandle world, HaylenHandle joint, uint32_t which, float* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints2DClient::kName, "getValue", {}}, [&] { *result = static_cast<Joints2DProvider*>(self)->getValue(world, joint, static_cast<Simulation2DClient::JointValue>(which)); });
    }

    static HaylenResult setValueEntry(void* self, HaylenHandle world, HaylenHandle joint, uint32_t which, float value, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints2DClient::kName, "setValue", {}}, [&] { static_cast<Joints2DProvider*>(self)->setValue(world, joint, static_cast<Simulation2DClient::JointValue>(which), value); });
    }

    static HaylenResult getVectorEntry(void* self, HaylenHandle world, HaylenHandle joint, uint32_t which, HaylenVec2* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints2DClient::kName, "getVector", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<Joints2DProvider*>(self)->getVector(world, joint, static_cast<Simulation2DClient::JointVector>(which))); });
    }

    static HaylenResult setVectorEntry(void* self, HaylenHandle world, HaylenHandle joint, uint32_t which, HaylenVec2 value, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints2DClient::kName, "setVector", {}}, [&] { static_cast<Joints2DProvider*>(self)->setVector(world, joint, static_cast<Simulation2DClient::JointVector>(which), haylen::core::ContractValues::fromC(value)); });
    }

    static HaylenResult setLimitsEntry(void* self, HaylenHandle world, HaylenHandle joint, float lower, float upper, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints2DClient::kName, "setLimits", {}}, [&] { static_cast<Joints2DProvider*>(self)->setLimits(world, joint, lower, upper); });
    }

    static HaylenResult getMotorEntry(void* self, HaylenHandle world, HaylenHandle joint, HaylenPhysics2DSimulation2DMotor* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints2DClient::kName, "getMotor", {}}, [&] { *result = Simulation2DClient::Motor::toC(static_cast<Joints2DProvider*>(self)->getMotor(world, joint)); });
    }

    static HaylenResult setMotorEntry(void* self, HaylenHandle world, HaylenHandle joint, const HaylenPhysics2DSimulation2DMotor* motor, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints2DClient::kName, "setMotor", {{motor == nullptr ? nullptr : &motor->header, HAYLEN_PHYSICS2D_SIMULATION2D_MOTOR_TYPE, "haylen.physics2d.Simulation2D.Motor"}}}, [&] {
            haylen::core::ContractChain::requireKnown(motor->header.next, static_cast<Joints2DProvider*>(self)->getKnownChains(), Joints2DClient::kName, "setMotor");
            static_cast<Joints2DProvider*>(self)->setMotor(world, joint, Simulation2DClient::Motor::fromC(*motor));
        });
        // clang-format on
    }

    static HaylenResult getSpringEntry(void* self, HaylenHandle world, HaylenHandle joint, HaylenPhysics2DSimulation2DSpring* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints2DClient::kName, "getSpring", {}}, [&] { *result = Simulation2DClient::Spring::toC(static_cast<Joints2DProvider*>(self)->getSpring(world, joint)); });
    }

    static HaylenResult setSpringEntry(void* self, HaylenHandle world, HaylenHandle joint, const HaylenPhysics2DSimulation2DSpring* spring, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints2DClient::kName, "setSpring", {{spring == nullptr ? nullptr : &spring->header, HAYLEN_PHYSICS2D_SIMULATION2D_SPRING_TYPE, "haylen.physics2d.Simulation2D.Spring"}}}, [&] {
            haylen::core::ContractChain::requireKnown(spring->header.next, static_cast<Joints2DProvider*>(self)->getKnownChains(), Joints2DClient::kName, "setSpring");
            static_cast<Joints2DProvider*>(self)->setSpring(world, joint, Simulation2DClient::Spring::fromC(*spring));
        });
        // clang-format on
    }

    static HaylenResult getConstraintSpringEntry(void* self, HaylenHandle world, HaylenHandle joint, HaylenPhysics2DSimulation2DSpring* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints2DClient::kName, "getConstraintSpring", {}}, [&] { *result = Simulation2DClient::Spring::toC(static_cast<Joints2DProvider*>(self)->getConstraintSpring(world, joint)); });
    }

    static HaylenResult setConstraintSpringEntry(void* self, HaylenHandle world, HaylenHandle joint, const HaylenPhysics2DSimulation2DSpring* spring, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints2DClient::kName, "setConstraintSpring", {{spring == nullptr ? nullptr : &spring->header, HAYLEN_PHYSICS2D_SIMULATION2D_SPRING_TYPE, "haylen.physics2d.Simulation2D.Spring"}}}, [&] {
            haylen::core::ContractChain::requireKnown(spring->header.next, static_cast<Joints2DProvider*>(self)->getKnownChains(), Joints2DClient::kName, "setConstraintSpring");
            static_cast<Joints2DProvider*>(self)->setConstraintSpring(world, joint, Simulation2DClient::Spring::fromC(*spring));
        });
        // clang-format on
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle world, HaylenHandle joint, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints2DClient::kName, "getInstance", {}}, [&] { *result = static_cast<Joints2DProvider*>(self)->getInstance(world, joint); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenPhysics2DJoints2DJointOfWorld* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Joints2DClient::kName, "fromInstance", {}}, [&] { *result = Joints2DClient::JointOfWorld::toC(static_cast<Joints2DProvider*>(self)->fromInstance(instance)); });
    }

    [[nodiscard]] static const HaylenPhysics2DJoints2DTable& getTable() noexcept {
        static constexpr HaylenPhysics2DJoints2DTable table{.add = &Joints2DProvider::addEntry, .remove = &Joints2DProvider::removeEntry, .listJoints = &Joints2DProvider::listJointsEntry, .getType = &Joints2DProvider::getTypeEntry, .getBodies = &Joints2DProvider::getBodiesEntry, .isEnabled = &Joints2DProvider::isEnabledEntry, .enable = &Joints2DProvider::enableEntry, .disable = &Joints2DProvider::disableEntry, .getLoad = &Joints2DProvider::getLoadEntry, .getBreakLimits = &Joints2DProvider::getBreakLimitsEntry, .setBreakLimits = &Joints2DProvider::setBreakLimitsEntry, .getValue = &Joints2DProvider::getValueEntry, .setValue = &Joints2DProvider::setValueEntry, .getVector = &Joints2DProvider::getVectorEntry, .setVector = &Joints2DProvider::setVectorEntry, .setLimits = &Joints2DProvider::setLimitsEntry, .getMotor = &Joints2DProvider::getMotorEntry, .setMotor = &Joints2DProvider::setMotorEntry, .getSpring = &Joints2DProvider::getSpringEntry, .setSpring = &Joints2DProvider::setSpringEntry, .getConstraintSpring = &Joints2DProvider::getConstraintSpringEntry, .setConstraintSpring = &Joints2DProvider::setConstraintSpringEntry, .getInstance = &Joints2DProvider::getInstanceEntry, .fromInstance = &Joints2DProvider::fromInstanceEntry};
        return table;
    }
};

} // namespace haylen::physics2d
