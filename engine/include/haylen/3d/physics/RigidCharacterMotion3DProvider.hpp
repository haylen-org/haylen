// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `eaae3070d5dc80e24eac3cd8d36ce196ad819a0c56df9239c197e3b2d5cbf00e`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/physics/BodyTransform3D.hpp"
#include "haylen/3d/physics/CharacterMotion3DClient.hpp"
#include "haylen/3d/physics/RigidCharacterMotion3DClient.hpp"
#include "haylen/3d/physics/Shape3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// The base of an implementation of `haylen.physics3d.RigidCharacterMotion3D`, whose object fills the table of the contract with the functions of the class.
class RigidCharacterMotion3DProvider {
  public:
    virtual ~RigidCharacterMotion3DProvider() = default;

    RigidCharacterMotion3DProvider(const RigidCharacterMotion3DProvider&) = delete;
    RigidCharacterMotion3DProvider& operator=(const RigidCharacterMotion3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] RigidCharacterMotion3DClient getClient() noexcept {
        return RigidCharacterMotion3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static RigidCharacterMotion3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<RigidCharacterMotion3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void findGround() noexcept = 0;
    [[nodiscard]] virtual haylen::math::Vec3 getVelocity() noexcept = 0;
    virtual void setVelocity(haylen::math::Vec3 value) noexcept = 0;
    [[nodiscard]] virtual BodyTransform3D getTransform() noexcept = 0;
    virtual void setTransform(const BodyTransform3D& value) = 0;
    [[nodiscard]] virtual CharacterMotion3DClient::Ground getGround() noexcept = 0;
    [[nodiscard]] virtual bool setShape(Shape3DClient shape, CharacterMotion3DClient::Fit fit) = 0;
    virtual void configure(const RigidCharacterMotion3DClient::Options& options) = 0;
    [[nodiscard]] virtual HaylenHandle getBodyId() noexcept = 0;
    virtual void release() noexcept = 0;

  protected:
    RigidCharacterMotion3DProvider() = default;

  private:
    static void findGroundEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<RigidCharacterMotion3DProvider*>(self)->findGround(); });
    }

    static HaylenVec3 getVelocityEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return haylen::core::ContractValues::toC(static_cast<RigidCharacterMotion3DProvider*>(self)->getVelocity()); });
    }

    static void setVelocityEntry(void* self, HaylenVec3 value) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<RigidCharacterMotion3DProvider*>(self)->setVelocity(haylen::core::ContractValues::fromC(value)); });
    }

    static void getTransformEntry(void* self, HaylenPhysics3DBodyTransform3D* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = BodyTransform3D::toC(static_cast<RigidCharacterMotion3DProvider*>(self)->getTransform()); });
    }

    static HaylenResult setTransformEntry(void* self, const HaylenPhysics3DBodyTransform3D* value, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, RigidCharacterMotion3DClient::kName, "setTransform", {{value == nullptr ? nullptr : &value->header, HAYLEN_PHYSICS3D_BODY_TRANSFORM3D_TYPE, "haylen.physics3d.BodyTransform3D"}}}, [&] {
            haylen::core::ContractChain::requireKnown(value->header.next, static_cast<RigidCharacterMotion3DProvider*>(self)->getKnownChains(), RigidCharacterMotion3DClient::kName, "setTransform");
            static_cast<RigidCharacterMotion3DProvider*>(self)->setTransform(BodyTransform3D::fromC(*value));
        });
        // clang-format on
    }

    static void getGroundEntry(void* self, HaylenPhysics3DCharacterMotion3DGround* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = CharacterMotion3DClient::Ground::toC(static_cast<RigidCharacterMotion3DProvider*>(self)->getGround()); });
    }

    static HaylenResult setShapeEntry(void* self, HaylenObject shape, uint32_t fit, bool* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, [&] {
            haylen::core::ContractArguments::require(shape, RigidCharacterMotion3DClient::kName, "setShape", "shape");
            *result = static_cast<RigidCharacterMotion3DProvider*>(self)->setShape(Shape3DClient(shape), static_cast<CharacterMotion3DClient::Fit>(fit));
        });
        // clang-format on
    }

    static HaylenResult configureEntry(void* self, const HaylenPhysics3DRigidCharacterMotion3DOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, RigidCharacterMotion3DClient::kName, "configure", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS3D_RIGID_CHARACTER_MOTION3D_OPTIONS_TYPE, "haylen.physics3d.RigidCharacterMotion3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<RigidCharacterMotion3DProvider*>(self)->getKnownChains(), RigidCharacterMotion3DClient::kName, "configure");
            haylen::core::ContractArguments::require(options->shape, RigidCharacterMotion3DClient::kName, "configure", "options.shape");
            static_cast<RigidCharacterMotion3DProvider*>(self)->configure(RigidCharacterMotion3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenHandle getBodyIdEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<RigidCharacterMotion3DProvider*>(self)->getBodyId(); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<RigidCharacterMotion3DProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenPhysics3DRigidCharacterMotion3DTable& getTable() noexcept {
        static constexpr HaylenPhysics3DRigidCharacterMotion3DTable table{.findGround = &RigidCharacterMotion3DProvider::findGroundEntry, .getVelocity = &RigidCharacterMotion3DProvider::getVelocityEntry, .setVelocity = &RigidCharacterMotion3DProvider::setVelocityEntry, .getTransform = &RigidCharacterMotion3DProvider::getTransformEntry, .setTransform = &RigidCharacterMotion3DProvider::setTransformEntry, .getGround = &RigidCharacterMotion3DProvider::getGroundEntry, .setShape = &RigidCharacterMotion3DProvider::setShapeEntry, .configure = &RigidCharacterMotion3DProvider::configureEntry, .getBodyId = &RigidCharacterMotion3DProvider::getBodyIdEntry, .release = &RigidCharacterMotion3DProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::physics3d
