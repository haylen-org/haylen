// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `0621d957bfc892d2e54b5497c114042bbe22392c4bbdc01a07b56f40832ef644`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/physics/Bodies3DClient.hpp"
#include "haylen/3d/physics/BodyTransform3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// The base of an implementation of `haylen.physics3d.Bodies3D`, whose object fills the table of the contract with the functions of the class.
class Bodies3DProvider {
  public:
    virtual ~Bodies3DProvider() = default;

    Bodies3DProvider(const Bodies3DProvider&) = delete;
    Bodies3DProvider& operator=(const Bodies3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Bodies3DClient getClient() noexcept {
        return Bodies3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Bodies3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Bodies3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Bodies3DClient getInner() const noexcept {
        return Bodies3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual Bodies3DClient::BodyOfNode findOfNode(std::uint64_t tree, std::uint64_t node) = 0;
    [[nodiscard]] virtual Bodies3DClient::NodeOfBody findNode(HaylenHandle world, HaylenHandle body) = 0;
    [[nodiscard]] virtual BodyTransform3D getTransform(HaylenHandle world, HaylenHandle body) = 0;
    virtual void setTransform(HaylenHandle world, HaylenHandle body, const BodyTransform3D& transform) = 0;
    virtual void moveTo(HaylenHandle world, HaylenHandle body, const BodyTransform3D& transform, float seconds) = 0;
    [[nodiscard]] virtual haylen::math::Vec3 getLinearVelocity(HaylenHandle world, HaylenHandle body) = 0;
    virtual void setLinearVelocity(HaylenHandle world, HaylenHandle body, haylen::math::Vec3 velocity) = 0;
    [[nodiscard]] virtual haylen::math::Vec3 getAngularVelocity(HaylenHandle world, HaylenHandle body) = 0;
    virtual void setAngularVelocity(HaylenHandle world, HaylenHandle body, haylen::math::Vec3 velocity) = 0;
    [[nodiscard]] virtual haylen::math::Vec3 getVelocityAt(HaylenHandle world, HaylenHandle body, haylen::math::Vec3 point) = 0;
    [[nodiscard]] virtual Bodies3DClient::Mass getMass(HaylenHandle world, HaylenHandle body) = 0;
    virtual void applyForce(HaylenHandle world, HaylenHandle body, haylen::math::Vec3 force, const Bodies3DClient::PushOptions& options) = 0;
    virtual void applyImpulse(HaylenHandle world, HaylenHandle body, haylen::math::Vec3 impulse, const Bodies3DClient::PushOptions& options) = 0;
    virtual void applyTorque(HaylenHandle world, HaylenHandle body, haylen::math::Vec3 torque, const Bodies3DClient::PushOptions& options) = 0;
    virtual void applyAngularImpulse(HaylenHandle world, HaylenHandle body, haylen::math::Vec3 impulse) = 0;
    [[nodiscard]] virtual bool isAwake(HaylenHandle world, HaylenHandle body) = 0;
    virtual void wake(HaylenHandle world, HaylenHandle body) = 0;
    virtual void sleep(HaylenHandle world, HaylenHandle body) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle world, HaylenHandle body) = 0;
    [[nodiscard]] virtual Bodies3DClient::BodyOfNode fromInstance(HaylenInstance instance) = 0;

  protected:
    Bodies3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult findOfNodeEntry(void* self, uint64_t tree, uint64_t node, HaylenPhysics3DBodies3DBodyOfNode* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies3DClient::kName, "findOfNode", {}}, [&] { *result = Bodies3DClient::BodyOfNode::toC(static_cast<Bodies3DProvider*>(self)->findOfNode(tree, node)); });
    }

    static HaylenResult findNodeEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenPhysics3DBodies3DNodeOfBody* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies3DClient::kName, "findNode", {}}, [&] { *result = Bodies3DClient::NodeOfBody::toC(static_cast<Bodies3DProvider*>(self)->findNode(world, body)); });
    }

    static HaylenResult getTransformEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenPhysics3DBodyTransform3D* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies3DClient::kName, "getTransform", {}}, [&] { *result = BodyTransform3D::toC(static_cast<Bodies3DProvider*>(self)->getTransform(world, body)); });
    }

    static HaylenResult setTransformEntry(void* self, HaylenHandle world, HaylenHandle body, const HaylenPhysics3DBodyTransform3D* transform, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies3DClient::kName, "setTransform", {{transform == nullptr ? nullptr : &transform->header, HAYLEN_PHYSICS3D_BODY_TRANSFORM3D_TYPE, "haylen.physics3d.BodyTransform3D"}}}, [&] {
            haylen::core::ContractChain::requireKnown(transform->header.next, static_cast<Bodies3DProvider*>(self)->getKnownChains(), Bodies3DClient::kName, "setTransform");
            static_cast<Bodies3DProvider*>(self)->setTransform(world, body, BodyTransform3D::fromC(*transform));
        });
        // clang-format on
    }

    static HaylenResult moveToEntry(void* self, HaylenHandle world, HaylenHandle body, const HaylenPhysics3DBodyTransform3D* transform, float seconds, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies3DClient::kName, "moveTo", {{transform == nullptr ? nullptr : &transform->header, HAYLEN_PHYSICS3D_BODY_TRANSFORM3D_TYPE, "haylen.physics3d.BodyTransform3D"}}}, [&] {
            haylen::core::ContractChain::requireKnown(transform->header.next, static_cast<Bodies3DProvider*>(self)->getKnownChains(), Bodies3DClient::kName, "moveTo");
            static_cast<Bodies3DProvider*>(self)->moveTo(world, body, BodyTransform3D::fromC(*transform), seconds);
        });
        // clang-format on
    }

    static HaylenResult getLinearVelocityEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenVec3* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies3DClient::kName, "getLinearVelocity", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<Bodies3DProvider*>(self)->getLinearVelocity(world, body)); });
    }

    static HaylenResult setLinearVelocityEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenVec3 velocity, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies3DClient::kName, "setLinearVelocity", {}}, [&] { static_cast<Bodies3DProvider*>(self)->setLinearVelocity(world, body, haylen::core::ContractValues::fromC(velocity)); });
    }

    static HaylenResult getAngularVelocityEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenVec3* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies3DClient::kName, "getAngularVelocity", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<Bodies3DProvider*>(self)->getAngularVelocity(world, body)); });
    }

    static HaylenResult setAngularVelocityEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenVec3 velocity, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies3DClient::kName, "setAngularVelocity", {}}, [&] { static_cast<Bodies3DProvider*>(self)->setAngularVelocity(world, body, haylen::core::ContractValues::fromC(velocity)); });
    }

    static HaylenResult getVelocityAtEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenVec3 point, HaylenVec3* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies3DClient::kName, "getVelocityAt", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<Bodies3DProvider*>(self)->getVelocityAt(world, body, haylen::core::ContractValues::fromC(point))); });
    }

    static HaylenResult getMassEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenPhysics3DBodies3DMass* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies3DClient::kName, "getMass", {}}, [&] { *result = Bodies3DClient::Mass::toC(static_cast<Bodies3DProvider*>(self)->getMass(world, body)); });
    }

    static HaylenResult applyForceEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenVec3 force, const HaylenPhysics3DBodies3DPushOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies3DClient::kName, "applyForce", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS3D_BODIES3D_PUSH_OPTIONS_TYPE, "haylen.physics3d.Bodies3D.PushOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Bodies3DProvider*>(self)->getKnownChains(), Bodies3DClient::kName, "applyForce");
            static_cast<Bodies3DProvider*>(self)->applyForce(world, body, haylen::core::ContractValues::fromC(force), Bodies3DClient::PushOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult applyImpulseEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenVec3 impulse, const HaylenPhysics3DBodies3DPushOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies3DClient::kName, "applyImpulse", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS3D_BODIES3D_PUSH_OPTIONS_TYPE, "haylen.physics3d.Bodies3D.PushOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Bodies3DProvider*>(self)->getKnownChains(), Bodies3DClient::kName, "applyImpulse");
            static_cast<Bodies3DProvider*>(self)->applyImpulse(world, body, haylen::core::ContractValues::fromC(impulse), Bodies3DClient::PushOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult applyTorqueEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenVec3 torque, const HaylenPhysics3DBodies3DPushOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies3DClient::kName, "applyTorque", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS3D_BODIES3D_PUSH_OPTIONS_TYPE, "haylen.physics3d.Bodies3D.PushOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Bodies3DProvider*>(self)->getKnownChains(), Bodies3DClient::kName, "applyTorque");
            static_cast<Bodies3DProvider*>(self)->applyTorque(world, body, haylen::core::ContractValues::fromC(torque), Bodies3DClient::PushOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult applyAngularImpulseEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenVec3 impulse, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies3DClient::kName, "applyAngularImpulse", {}}, [&] { static_cast<Bodies3DProvider*>(self)->applyAngularImpulse(world, body, haylen::core::ContractValues::fromC(impulse)); });
    }

    static HaylenResult isAwakeEntry(void* self, HaylenHandle world, HaylenHandle body, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies3DClient::kName, "isAwake", {}}, [&] { *result = static_cast<Bodies3DProvider*>(self)->isAwake(world, body); });
    }

    static HaylenResult wakeEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies3DClient::kName, "wake", {}}, [&] { static_cast<Bodies3DProvider*>(self)->wake(world, body); });
    }

    static HaylenResult sleepEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies3DClient::kName, "sleep", {}}, [&] { static_cast<Bodies3DProvider*>(self)->sleep(world, body); });
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies3DClient::kName, "getInstance", {}}, [&] { *result = static_cast<Bodies3DProvider*>(self)->getInstance(world, body); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenPhysics3DBodies3DBodyOfNode* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Bodies3DClient::kName, "fromInstance", {}}, [&] { *result = Bodies3DClient::BodyOfNode::toC(static_cast<Bodies3DProvider*>(self)->fromInstance(instance)); });
    }

    [[nodiscard]] static const HaylenPhysics3DBodies3DTable& getTable() noexcept {
        static constexpr HaylenPhysics3DBodies3DTable table{.findOfNode = &Bodies3DProvider::findOfNodeEntry, .findNode = &Bodies3DProvider::findNodeEntry, .getTransform = &Bodies3DProvider::getTransformEntry, .setTransform = &Bodies3DProvider::setTransformEntry, .moveTo = &Bodies3DProvider::moveToEntry, .getLinearVelocity = &Bodies3DProvider::getLinearVelocityEntry, .setLinearVelocity = &Bodies3DProvider::setLinearVelocityEntry, .getAngularVelocity = &Bodies3DProvider::getAngularVelocityEntry, .setAngularVelocity = &Bodies3DProvider::setAngularVelocityEntry, .getVelocityAt = &Bodies3DProvider::getVelocityAtEntry, .getMass = &Bodies3DProvider::getMassEntry, .applyForce = &Bodies3DProvider::applyForceEntry, .applyImpulse = &Bodies3DProvider::applyImpulseEntry, .applyTorque = &Bodies3DProvider::applyTorqueEntry, .applyAngularImpulse = &Bodies3DProvider::applyAngularImpulseEntry, .isAwake = &Bodies3DProvider::isAwakeEntry, .wake = &Bodies3DProvider::wakeEntry, .sleep = &Bodies3DProvider::sleepEntry, .getInstance = &Bodies3DProvider::getInstanceEntry, .fromInstance = &Bodies3DProvider::fromInstanceEntry};
        return table;
    }
};

} // namespace haylen::physics3d
