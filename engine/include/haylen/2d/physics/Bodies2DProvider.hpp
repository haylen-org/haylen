// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `6380be4985cc3eff05cbf3c70c4a4ffe3c5e20393f649af786417c73d9c3d2ae`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/2d/physics/Bodies2DClient.hpp"
#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// The base of an implementation of `haylen.physics2d.Bodies2D`, whose object fills the table of the contract with the functions of the class.
class Bodies2DProvider {
  public:
    virtual ~Bodies2DProvider() = default;

    Bodies2DProvider(const Bodies2DProvider&) = delete;
    Bodies2DProvider& operator=(const Bodies2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Bodies2DClient getClient() noexcept {
        return Bodies2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Bodies2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Bodies2DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Bodies2DClient getInner() const noexcept {
        return Bodies2DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual Bodies2DClient::BodyOfNode findOfNode(std::uint64_t tree, std::uint64_t node) = 0;
    [[nodiscard]] virtual Bodies2DClient::NodeOfBody findNode(HaylenHandle world, HaylenHandle body) = 0;
    [[nodiscard]] virtual Simulation2DClient::BodyTransform getTransform(HaylenHandle world, HaylenHandle body) = 0;
    virtual void setTransform(HaylenHandle world, HaylenHandle body, const Simulation2DClient::BodyTransform& transform) = 0;
    virtual void moveTo(HaylenHandle world, HaylenHandle body, const Simulation2DClient::BodyTransform& transform, float seconds) = 0;
    [[nodiscard]] virtual haylen::math::Vec2 getLinearVelocity(HaylenHandle world, HaylenHandle body) = 0;
    virtual void setLinearVelocity(HaylenHandle world, HaylenHandle body, haylen::math::Vec2 velocity) = 0;
    [[nodiscard]] virtual float getAngularVelocity(HaylenHandle world, HaylenHandle body) = 0;
    virtual void setAngularVelocity(HaylenHandle world, HaylenHandle body, float velocity) = 0;
    [[nodiscard]] virtual haylen::math::Vec2 getVelocityAt(HaylenHandle world, HaylenHandle body, haylen::math::Vec2 point) = 0;
    [[nodiscard]] virtual Bodies2DClient::Mass getMass(HaylenHandle world, HaylenHandle body) = 0;
    virtual void applyForce(HaylenHandle world, HaylenHandle body, haylen::math::Vec2 force, const Bodies2DClient::PushOptions& options) = 0;
    virtual void applyImpulse(HaylenHandle world, HaylenHandle body, haylen::math::Vec2 impulse, const Bodies2DClient::PushOptions& options) = 0;
    virtual void applyTorque(HaylenHandle world, HaylenHandle body, float torque, const Bodies2DClient::PushOptions& options) = 0;
    virtual void applyAngularImpulse(HaylenHandle world, HaylenHandle body, float impulse) = 0;
    [[nodiscard]] virtual bool isAwake(HaylenHandle world, HaylenHandle body) = 0;
    virtual void wake(HaylenHandle world, HaylenHandle body) = 0;
    virtual void sleep(HaylenHandle world, HaylenHandle body) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle world, HaylenHandle body) = 0;
    [[nodiscard]] virtual Bodies2DClient::BodyOfNode fromInstance(HaylenInstance instance) = 0;

  protected:
    Bodies2DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult findOfNodeEntry(void* self, uint64_t tree, uint64_t node, HaylenPhysics2DBodies2DBodyOfNode* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies2DClient::kName, "findOfNode", {}}, [&] { *result = Bodies2DClient::BodyOfNode::toC(static_cast<Bodies2DProvider*>(self)->findOfNode(tree, node)); });
    }

    static HaylenResult findNodeEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenPhysics2DBodies2DNodeOfBody* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies2DClient::kName, "findNode", {}}, [&] { *result = Bodies2DClient::NodeOfBody::toC(static_cast<Bodies2DProvider*>(self)->findNode(world, body)); });
    }

    static HaylenResult getTransformEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenPhysics2DSimulation2DBodyTransform* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies2DClient::kName, "getTransform", {}}, [&] { *result = Simulation2DClient::BodyTransform::toC(static_cast<Bodies2DProvider*>(self)->getTransform(world, body)); });
    }

    static HaylenResult setTransformEntry(void* self, HaylenHandle world, HaylenHandle body, const HaylenPhysics2DSimulation2DBodyTransform* transform, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies2DClient::kName, "setTransform", {{transform == nullptr ? nullptr : &transform->header, HAYLEN_PHYSICS2D_SIMULATION2D_BODY_TRANSFORM_TYPE, "haylen.physics2d.Simulation2D.BodyTransform"}}}, [&] {
            haylen::core::ContractChain::requireKnown(transform->header.next, static_cast<Bodies2DProvider*>(self)->getKnownChains(), Bodies2DClient::kName, "setTransform");
            static_cast<Bodies2DProvider*>(self)->setTransform(world, body, Simulation2DClient::BodyTransform::fromC(*transform));
        });
        // clang-format on
    }

    static HaylenResult moveToEntry(void* self, HaylenHandle world, HaylenHandle body, const HaylenPhysics2DSimulation2DBodyTransform* transform, float seconds, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies2DClient::kName, "moveTo", {{transform == nullptr ? nullptr : &transform->header, HAYLEN_PHYSICS2D_SIMULATION2D_BODY_TRANSFORM_TYPE, "haylen.physics2d.Simulation2D.BodyTransform"}}}, [&] {
            haylen::core::ContractChain::requireKnown(transform->header.next, static_cast<Bodies2DProvider*>(self)->getKnownChains(), Bodies2DClient::kName, "moveTo");
            static_cast<Bodies2DProvider*>(self)->moveTo(world, body, Simulation2DClient::BodyTransform::fromC(*transform), seconds);
        });
        // clang-format on
    }

    static HaylenResult getLinearVelocityEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenVec2* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies2DClient::kName, "getLinearVelocity", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<Bodies2DProvider*>(self)->getLinearVelocity(world, body)); });
    }

    static HaylenResult setLinearVelocityEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenVec2 velocity, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies2DClient::kName, "setLinearVelocity", {}}, [&] { static_cast<Bodies2DProvider*>(self)->setLinearVelocity(world, body, haylen::core::ContractValues::fromC(velocity)); });
    }

    static HaylenResult getAngularVelocityEntry(void* self, HaylenHandle world, HaylenHandle body, float* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies2DClient::kName, "getAngularVelocity", {}}, [&] { *result = static_cast<Bodies2DProvider*>(self)->getAngularVelocity(world, body); });
    }

    static HaylenResult setAngularVelocityEntry(void* self, HaylenHandle world, HaylenHandle body, float velocity, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies2DClient::kName, "setAngularVelocity", {}}, [&] { static_cast<Bodies2DProvider*>(self)->setAngularVelocity(world, body, velocity); });
    }

    static HaylenResult getVelocityAtEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenVec2 point, HaylenVec2* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies2DClient::kName, "getVelocityAt", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<Bodies2DProvider*>(self)->getVelocityAt(world, body, haylen::core::ContractValues::fromC(point))); });
    }

    static HaylenResult getMassEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenPhysics2DBodies2DMass* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies2DClient::kName, "getMass", {}}, [&] { *result = Bodies2DClient::Mass::toC(static_cast<Bodies2DProvider*>(self)->getMass(world, body)); });
    }

    static HaylenResult applyForceEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenVec2 force, const HaylenPhysics2DBodies2DPushOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies2DClient::kName, "applyForce", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS2D_BODIES2D_PUSH_OPTIONS_TYPE, "haylen.physics2d.Bodies2D.PushOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Bodies2DProvider*>(self)->getKnownChains(), Bodies2DClient::kName, "applyForce");
            static_cast<Bodies2DProvider*>(self)->applyForce(world, body, haylen::core::ContractValues::fromC(force), Bodies2DClient::PushOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult applyImpulseEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenVec2 impulse, const HaylenPhysics2DBodies2DPushOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies2DClient::kName, "applyImpulse", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS2D_BODIES2D_PUSH_OPTIONS_TYPE, "haylen.physics2d.Bodies2D.PushOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Bodies2DProvider*>(self)->getKnownChains(), Bodies2DClient::kName, "applyImpulse");
            static_cast<Bodies2DProvider*>(self)->applyImpulse(world, body, haylen::core::ContractValues::fromC(impulse), Bodies2DClient::PushOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult applyTorqueEntry(void* self, HaylenHandle world, HaylenHandle body, float torque, const HaylenPhysics2DBodies2DPushOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies2DClient::kName, "applyTorque", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS2D_BODIES2D_PUSH_OPTIONS_TYPE, "haylen.physics2d.Bodies2D.PushOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Bodies2DProvider*>(self)->getKnownChains(), Bodies2DClient::kName, "applyTorque");
            static_cast<Bodies2DProvider*>(self)->applyTorque(world, body, torque, Bodies2DClient::PushOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult applyAngularImpulseEntry(void* self, HaylenHandle world, HaylenHandle body, float impulse, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies2DClient::kName, "applyAngularImpulse", {}}, [&] { static_cast<Bodies2DProvider*>(self)->applyAngularImpulse(world, body, impulse); });
    }

    static HaylenResult isAwakeEntry(void* self, HaylenHandle world, HaylenHandle body, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies2DClient::kName, "isAwake", {}}, [&] { *result = static_cast<Bodies2DProvider*>(self)->isAwake(world, body); });
    }

    static HaylenResult wakeEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies2DClient::kName, "wake", {}}, [&] { static_cast<Bodies2DProvider*>(self)->wake(world, body); });
    }

    static HaylenResult sleepEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies2DClient::kName, "sleep", {}}, [&] { static_cast<Bodies2DProvider*>(self)->sleep(world, body); });
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies2DClient::kName, "getInstance", {}}, [&] { *result = static_cast<Bodies2DProvider*>(self)->getInstance(world, body); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenPhysics2DBodies2DBodyOfNode* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies2DClient::kName, "fromInstance", {}}, [&] { *result = Bodies2DClient::BodyOfNode::toC(static_cast<Bodies2DProvider*>(self)->fromInstance(instance)); });
    }

    [[nodiscard]] static const HaylenPhysics2DBodies2DTable& getTable() noexcept {
        static constexpr HaylenPhysics2DBodies2DTable table{.findOfNode = &Bodies2DProvider::findOfNodeEntry, .findNode = &Bodies2DProvider::findNodeEntry, .getTransform = &Bodies2DProvider::getTransformEntry, .setTransform = &Bodies2DProvider::setTransformEntry, .moveTo = &Bodies2DProvider::moveToEntry, .getLinearVelocity = &Bodies2DProvider::getLinearVelocityEntry, .setLinearVelocity = &Bodies2DProvider::setLinearVelocityEntry, .getAngularVelocity = &Bodies2DProvider::getAngularVelocityEntry, .setAngularVelocity = &Bodies2DProvider::setAngularVelocityEntry, .getVelocityAt = &Bodies2DProvider::getVelocityAtEntry, .getMass = &Bodies2DProvider::getMassEntry, .applyForce = &Bodies2DProvider::applyForceEntry, .applyImpulse = &Bodies2DProvider::applyImpulseEntry, .applyTorque = &Bodies2DProvider::applyTorqueEntry, .applyAngularImpulse = &Bodies2DProvider::applyAngularImpulseEntry, .isAwake = &Bodies2DProvider::isAwakeEntry, .wake = &Bodies2DProvider::wakeEntry, .sleep = &Bodies2DProvider::sleepEntry, .getInstance = &Bodies2DProvider::getInstanceEntry, .fromInstance = &Bodies2DProvider::fromInstanceEntry};
        return table;
    }
};

} // namespace haylen::physics2d
