// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `4bdf7d615aed6b85b7fd2fdf0b24595c20b8d774653109eb842f14043cf8c80e`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/physics/BodyTransform3D.hpp"
#include "haylen/3d/physics/CharacterMotion3DClient.hpp"
#include "haylen/3d/physics/Characters3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// The base of an implementation of `haylen.physics3d.Characters3D`, whose object fills the table of the contract with the functions of the class.
class Characters3DProvider {
  public:
    virtual ~Characters3DProvider() = default;

    Characters3DProvider(const Characters3DProvider&) = delete;
    Characters3DProvider& operator=(const Characters3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Characters3DClient getClient() noexcept {
        return Characters3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Characters3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Characters3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Characters3DClient getInner() const noexcept {
        return Characters3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual Characters3DClient::Options getDefaultOptions() noexcept = 0;
    [[nodiscard]] virtual Characters3DClient::RigidOptions getDefaultRigidOptions() noexcept = 0;
    [[nodiscard]] virtual HaylenHandle create(HaylenHandle world, HaylenOwner owner, const Characters3DClient::Options& options) = 0;
    [[nodiscard]] virtual HaylenHandle createRigid(HaylenHandle world, HaylenOwner owner, const Characters3DClient::RigidOptions& options) = 0;
    virtual void release(HaylenHandle character) = 0;
    virtual void listCharacters(HaylenHandle world, HaylenSink characters) = 0;
    [[nodiscard]] virtual HaylenHandle findOfBody(HaylenHandle world, HaylenHandle body) = 0;
    [[nodiscard]] virtual bool isRigid(HaylenHandle character) = 0;
    [[nodiscard]] virtual haylen::math::Vec3 getVelocity(HaylenHandle character) = 0;
    virtual void setVelocity(HaylenHandle character, haylen::math::Vec3 velocity) = 0;
    virtual void update(HaylenHandle character, float seconds) = 0;
    [[nodiscard]] virtual BodyTransform3D getTransform(HaylenHandle character) = 0;
    virtual void setTransform(HaylenHandle character, const BodyTransform3D& transform) = 0;
    [[nodiscard]] virtual CharacterMotion3DClient::Ground getGround(HaylenHandle character) = 0;
    [[nodiscard]] virtual bool switchShape(HaylenHandle character, HaylenHandle shape) = 0;
    [[nodiscard]] virtual HaylenHandle getBody(HaylenHandle character) = 0;
    virtual void configure(HaylenHandle character, const Characters3DClient::Options& options) = 0;
    virtual void configureRigid(HaylenHandle character, const Characters3DClient::RigidSettings& options) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle character) = 0;
    [[nodiscard]] virtual HaylenHandle fromInstance(HaylenInstance instance) = 0;

  protected:
    Characters3DProvider() = default;

  private:
    HaylenObject inner{};

    static void getDefaultOptionsEntry(void* self, HaylenPhysics3DCharacters3DOptions* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Characters3DClient::kName, "getDefaultOptions", {}}, [&]() noexcept { *result = Characters3DClient::Options::toC(static_cast<Characters3DProvider*>(self)->getDefaultOptions()); });
    }

    static void getDefaultRigidOptionsEntry(void* self, HaylenPhysics3DCharacters3DRigidOptions* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Characters3DClient::kName, "getDefaultRigidOptions", {}}, [&]() noexcept { *result = Characters3DClient::RigidOptions::toC(static_cast<Characters3DProvider*>(self)->getDefaultRigidOptions()); });
    }

    static HaylenResult createEntry(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics3DCharacters3DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters3DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS3D_CHARACTERS3D_OPTIONS_TYPE, "haylen.physics3d.Characters3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Characters3DProvider*>(self)->getKnownChains(), Characters3DClient::kName, "create");
            *result = static_cast<Characters3DProvider*>(self)->create(world, owner, Characters3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult createRigidEntry(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics3DCharacters3DRigidOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters3DClient::kName, "createRigid", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS3D_CHARACTERS3D_RIGID_OPTIONS_TYPE, "haylen.physics3d.Characters3D.RigidOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Characters3DProvider*>(self)->getKnownChains(), Characters3DClient::kName, "createRigid");
            *result = static_cast<Characters3DProvider*>(self)->createRigid(world, owner, Characters3DClient::RigidOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle character, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters3DClient::kName, "release", {}}, [&] { static_cast<Characters3DProvider*>(self)->release(character); });
    }

    static HaylenResult listCharactersEntry(void* self, HaylenHandle world, HaylenSink characters, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters3DClient::kName, "listCharacters", {}}, [&] { static_cast<Characters3DProvider*>(self)->listCharacters(world, characters); });
    }

    static HaylenResult findOfBodyEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters3DClient::kName, "findOfBody", {}}, [&] { *result = static_cast<Characters3DProvider*>(self)->findOfBody(world, body); });
    }

    static HaylenResult isRigidEntry(void* self, HaylenHandle character, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters3DClient::kName, "isRigid", {}}, [&] { *result = static_cast<Characters3DProvider*>(self)->isRigid(character); });
    }

    static HaylenResult getVelocityEntry(void* self, HaylenHandle character, HaylenVec3* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters3DClient::kName, "getVelocity", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<Characters3DProvider*>(self)->getVelocity(character)); });
    }

    static HaylenResult setVelocityEntry(void* self, HaylenHandle character, HaylenVec3 velocity, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters3DClient::kName, "setVelocity", {}}, [&] { static_cast<Characters3DProvider*>(self)->setVelocity(character, haylen::core::ContractValues::fromC(velocity)); });
    }

    static HaylenResult updateEntry(void* self, HaylenHandle character, float seconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters3DClient::kName, "update", {}}, [&] { static_cast<Characters3DProvider*>(self)->update(character, seconds); });
    }

    static HaylenResult getTransformEntry(void* self, HaylenHandle character, HaylenPhysics3DBodyTransform3D* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters3DClient::kName, "getTransform", {}}, [&] { *result = BodyTransform3D::toC(static_cast<Characters3DProvider*>(self)->getTransform(character)); });
    }

    static HaylenResult setTransformEntry(void* self, HaylenHandle character, const HaylenPhysics3DBodyTransform3D* transform, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters3DClient::kName, "setTransform", {{transform == nullptr ? nullptr : &transform->header, HAYLEN_PHYSICS3D_BODY_TRANSFORM3D_TYPE, "haylen.physics3d.BodyTransform3D"}}}, [&] {
            haylen::core::ContractChain::requireKnown(transform->header.next, static_cast<Characters3DProvider*>(self)->getKnownChains(), Characters3DClient::kName, "setTransform");
            static_cast<Characters3DProvider*>(self)->setTransform(character, BodyTransform3D::fromC(*transform));
        });
        // clang-format on
    }

    static HaylenResult getGroundEntry(void* self, HaylenHandle character, HaylenPhysics3DCharacterMotion3DGround* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters3DClient::kName, "getGround", {}}, [&] { *result = CharacterMotion3DClient::Ground::toC(static_cast<Characters3DProvider*>(self)->getGround(character)); });
    }

    static HaylenResult switchShapeEntry(void* self, HaylenHandle character, HaylenHandle shape, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters3DClient::kName, "switchShape", {}}, [&] { *result = static_cast<Characters3DProvider*>(self)->switchShape(character, shape); });
    }

    static HaylenResult getBodyEntry(void* self, HaylenHandle character, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters3DClient::kName, "getBody", {}}, [&] { *result = static_cast<Characters3DProvider*>(self)->getBody(character); });
    }

    static HaylenResult configureEntry(void* self, HaylenHandle character, const HaylenPhysics3DCharacters3DOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters3DClient::kName, "configure", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS3D_CHARACTERS3D_OPTIONS_TYPE, "haylen.physics3d.Characters3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Characters3DProvider*>(self)->getKnownChains(), Characters3DClient::kName, "configure");
            static_cast<Characters3DProvider*>(self)->configure(character, Characters3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult configureRigidEntry(void* self, HaylenHandle character, const HaylenPhysics3DCharacters3DRigidSettings* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters3DClient::kName, "configureRigid", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS3D_CHARACTERS3D_RIGID_SETTINGS_TYPE, "haylen.physics3d.Characters3D.RigidSettings"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Characters3DProvider*>(self)->getKnownChains(), Characters3DClient::kName, "configureRigid");
            static_cast<Characters3DProvider*>(self)->configureRigid(character, Characters3DClient::RigidSettings::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle character, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters3DClient::kName, "getInstance", {}}, [&] { *result = static_cast<Characters3DProvider*>(self)->getInstance(character); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters3DClient::kName, "fromInstance", {}}, [&] { *result = static_cast<Characters3DProvider*>(self)->fromInstance(instance); });
    }

    [[nodiscard]] static const HaylenPhysics3DCharacters3DTable& getTable() noexcept {
        static constexpr HaylenPhysics3DCharacters3DTable table{.getDefaultOptions = &Characters3DProvider::getDefaultOptionsEntry, .getDefaultRigidOptions = &Characters3DProvider::getDefaultRigidOptionsEntry, .create = &Characters3DProvider::createEntry, .createRigid = &Characters3DProvider::createRigidEntry, .release = &Characters3DProvider::releaseEntry, .listCharacters = &Characters3DProvider::listCharactersEntry, .findOfBody = &Characters3DProvider::findOfBodyEntry, .isRigid = &Characters3DProvider::isRigidEntry, .getVelocity = &Characters3DProvider::getVelocityEntry, .setVelocity = &Characters3DProvider::setVelocityEntry, .update = &Characters3DProvider::updateEntry, .getTransform = &Characters3DProvider::getTransformEntry, .setTransform = &Characters3DProvider::setTransformEntry, .getGround = &Characters3DProvider::getGroundEntry, .switchShape = &Characters3DProvider::switchShapeEntry, .getBody = &Characters3DProvider::getBodyEntry, .configure = &Characters3DProvider::configureEntry, .configureRigid = &Characters3DProvider::configureRigidEntry, .getInstance = &Characters3DProvider::getInstanceEntry, .fromInstance = &Characters3DProvider::fromInstanceEntry};
        return table;
    }
};

} // namespace haylen::physics3d
