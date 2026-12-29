// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `31d84e8b704916bfd23dafe23ddc7abc778cc540edb054902acbaa8158956f61`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/2d/physics/CharacterMotion2DClient.hpp"
#include "haylen/2d/physics/Characters2DClient.hpp"
#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// The base of an implementation of `haylen.physics2d.Characters2D`, whose object fills the table of the contract with the functions of the class.
class Characters2DProvider {
  public:
    virtual ~Characters2DProvider() = default;

    Characters2DProvider(const Characters2DProvider&) = delete;
    Characters2DProvider& operator=(const Characters2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Characters2DClient getClient() noexcept {
        return Characters2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Characters2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Characters2DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Characters2DClient getInner() const noexcept {
        return Characters2DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual Simulation2DClient::CharacterOptions getDefaultOptions() noexcept = 0;
    [[nodiscard]] virtual Characters2DClient::RigidOptions getDefaultRigidOptions() noexcept = 0;
    [[nodiscard]] virtual HaylenHandle create(HaylenHandle world, HaylenOwner owner, const Simulation2DClient::CharacterOptions& options) = 0;
    [[nodiscard]] virtual HaylenHandle createRigid(HaylenHandle world, HaylenOwner owner, const Characters2DClient::RigidOptions& options) = 0;
    virtual void release(HaylenHandle character) = 0;
    virtual void listCharacters(HaylenHandle world, HaylenSink characters) = 0;
    [[nodiscard]] virtual HaylenHandle findOfBody(HaylenHandle world, HaylenHandle body) = 0;
    [[nodiscard]] virtual bool isRigid(HaylenHandle character) = 0;
    [[nodiscard]] virtual haylen::math::Vec2 move(HaylenHandle character, haylen::math::Vec2 delta) = 0;
    [[nodiscard]] virtual haylen::math::Vec2 clip(HaylenHandle character, haylen::math::Vec2 velocity) = 0;
    virtual void dropThrough(HaylenHandle character, float seconds) = 0;
    [[nodiscard]] virtual haylen::math::Vec2 getVelocity(HaylenHandle character) = 0;
    virtual void setVelocity(HaylenHandle character, haylen::math::Vec2 velocity) = 0;
    virtual void setPosition(HaylenHandle character, haylen::math::Vec2 position) = 0;
    [[nodiscard]] virtual CharacterMotion2DClient::State getState(HaylenHandle character) = 0;
    [[nodiscard]] virtual CharacterMotion2DClient::Ground getGround(HaylenHandle character) = 0;
    [[nodiscard]] virtual bool switchShape(HaylenHandle character, HaylenHandle shape) = 0;
    [[nodiscard]] virtual HaylenHandle getBody(HaylenHandle character) = 0;
    virtual void configure(HaylenHandle character, const CharacterMotion2DClient::Options& options) = 0;
    virtual void configureRigid(HaylenHandle character, const Characters2DClient::RigidSettings& options) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle character) = 0;
    [[nodiscard]] virtual HaylenHandle fromInstance(HaylenInstance instance) = 0;

  protected:
    Characters2DProvider() = default;

  private:
    HaylenObject inner{};

    static void getDefaultOptionsEntry(void* self, HaylenPhysics2DSimulation2DCharacterOptions* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Characters2DClient::kName, "getDefaultOptions", {}}, [&]() noexcept { *result = Simulation2DClient::CharacterOptions::toC(static_cast<Characters2DProvider*>(self)->getDefaultOptions()); });
    }

    static void getDefaultRigidOptionsEntry(void* self, HaylenPhysics2DCharacters2DRigidOptions* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Characters2DClient::kName, "getDefaultRigidOptions", {}}, [&]() noexcept { *result = Characters2DClient::RigidOptions::toC(static_cast<Characters2DProvider*>(self)->getDefaultRigidOptions()); });
    }

    static HaylenResult createEntry(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics2DSimulation2DCharacterOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters2DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS2D_SIMULATION2D_CHARACTER_OPTIONS_TYPE, "haylen.physics2d.Simulation2D.CharacterOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Characters2DProvider*>(self)->getKnownChains(), Characters2DClient::kName, "create");
            *result = static_cast<Characters2DProvider*>(self)->create(world, owner, Simulation2DClient::CharacterOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult createRigidEntry(void* self, HaylenHandle world, HaylenOwner owner, const HaylenPhysics2DCharacters2DRigidOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters2DClient::kName, "createRigid", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS2D_CHARACTERS2D_RIGID_OPTIONS_TYPE, "haylen.physics2d.Characters2D.RigidOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Characters2DProvider*>(self)->getKnownChains(), Characters2DClient::kName, "createRigid");
            *result = static_cast<Characters2DProvider*>(self)->createRigid(world, owner, Characters2DClient::RigidOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle character, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters2DClient::kName, "release", {}}, [&] { static_cast<Characters2DProvider*>(self)->release(character); });
    }

    static HaylenResult listCharactersEntry(void* self, HaylenHandle world, HaylenSink characters, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters2DClient::kName, "listCharacters", {}}, [&] { static_cast<Characters2DProvider*>(self)->listCharacters(world, characters); });
    }

    static HaylenResult findOfBodyEntry(void* self, HaylenHandle world, HaylenHandle body, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters2DClient::kName, "findOfBody", {}}, [&] { *result = static_cast<Characters2DProvider*>(self)->findOfBody(world, body); });
    }

    static HaylenResult isRigidEntry(void* self, HaylenHandle character, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters2DClient::kName, "isRigid", {}}, [&] { *result = static_cast<Characters2DProvider*>(self)->isRigid(character); });
    }

    static HaylenResult moveEntry(void* self, HaylenHandle character, HaylenVec2 delta, HaylenVec2* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters2DClient::kName, "move", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<Characters2DProvider*>(self)->move(character, haylen::core::ContractValues::fromC(delta))); });
    }

    static HaylenResult clipEntry(void* self, HaylenHandle character, HaylenVec2 velocity, HaylenVec2* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters2DClient::kName, "clip", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<Characters2DProvider*>(self)->clip(character, haylen::core::ContractValues::fromC(velocity))); });
    }

    static HaylenResult dropThroughEntry(void* self, HaylenHandle character, float seconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters2DClient::kName, "dropThrough", {}}, [&] { static_cast<Characters2DProvider*>(self)->dropThrough(character, seconds); });
    }

    static HaylenResult getVelocityEntry(void* self, HaylenHandle character, HaylenVec2* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters2DClient::kName, "getVelocity", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<Characters2DProvider*>(self)->getVelocity(character)); });
    }

    static HaylenResult setVelocityEntry(void* self, HaylenHandle character, HaylenVec2 velocity, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters2DClient::kName, "setVelocity", {}}, [&] { static_cast<Characters2DProvider*>(self)->setVelocity(character, haylen::core::ContractValues::fromC(velocity)); });
    }

    static HaylenResult setPositionEntry(void* self, HaylenHandle character, HaylenVec2 position, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters2DClient::kName, "setPosition", {}}, [&] { static_cast<Characters2DProvider*>(self)->setPosition(character, haylen::core::ContractValues::fromC(position)); });
    }

    static HaylenResult getStateEntry(void* self, HaylenHandle character, HaylenPhysics2DCharacterMotion2DState* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters2DClient::kName, "getState", {}}, [&] { *result = CharacterMotion2DClient::State::toC(static_cast<Characters2DProvider*>(self)->getState(character)); });
    }

    static HaylenResult getGroundEntry(void* self, HaylenHandle character, HaylenPhysics2DCharacterMotion2DGround* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters2DClient::kName, "getGround", {}}, [&] { *result = CharacterMotion2DClient::Ground::toC(static_cast<Characters2DProvider*>(self)->getGround(character)); });
    }

    static HaylenResult switchShapeEntry(void* self, HaylenHandle character, HaylenHandle shape, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters2DClient::kName, "switchShape", {}}, [&] { *result = static_cast<Characters2DProvider*>(self)->switchShape(character, shape); });
    }

    static HaylenResult getBodyEntry(void* self, HaylenHandle character, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters2DClient::kName, "getBody", {}}, [&] { *result = static_cast<Characters2DProvider*>(self)->getBody(character); });
    }

    static HaylenResult configureEntry(void* self, HaylenHandle character, const HaylenPhysics2DCharacterMotion2DOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters2DClient::kName, "configure", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS2D_CHARACTER_MOTION2D_OPTIONS_TYPE, "haylen.physics2d.CharacterMotion2D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Characters2DProvider*>(self)->getKnownChains(), Characters2DClient::kName, "configure");
            static_cast<Characters2DProvider*>(self)->configure(character, CharacterMotion2DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult configureRigidEntry(void* self, HaylenHandle character, const HaylenPhysics2DCharacters2DRigidSettings* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters2DClient::kName, "configureRigid", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS2D_CHARACTERS2D_RIGID_SETTINGS_TYPE, "haylen.physics2d.Characters2D.RigidSettings"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Characters2DProvider*>(self)->getKnownChains(), Characters2DClient::kName, "configureRigid");
            static_cast<Characters2DProvider*>(self)->configureRigid(character, Characters2DClient::RigidSettings::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle character, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters2DClient::kName, "getInstance", {}}, [&] { *result = static_cast<Characters2DProvider*>(self)->getInstance(character); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Characters2DClient::kName, "fromInstance", {}}, [&] { *result = static_cast<Characters2DProvider*>(self)->fromInstance(instance); });
    }

    [[nodiscard]] static const HaylenPhysics2DCharacters2DTable& getTable() noexcept {
        static constexpr HaylenPhysics2DCharacters2DTable table{.getDefaultOptions = &Characters2DProvider::getDefaultOptionsEntry, .getDefaultRigidOptions = &Characters2DProvider::getDefaultRigidOptionsEntry, .create = &Characters2DProvider::createEntry, .createRigid = &Characters2DProvider::createRigidEntry, .release = &Characters2DProvider::releaseEntry, .listCharacters = &Characters2DProvider::listCharactersEntry, .findOfBody = &Characters2DProvider::findOfBodyEntry, .isRigid = &Characters2DProvider::isRigidEntry, .move = &Characters2DProvider::moveEntry, .clip = &Characters2DProvider::clipEntry, .dropThrough = &Characters2DProvider::dropThroughEntry, .getVelocity = &Characters2DProvider::getVelocityEntry, .setVelocity = &Characters2DProvider::setVelocityEntry, .setPosition = &Characters2DProvider::setPositionEntry, .getState = &Characters2DProvider::getStateEntry, .getGround = &Characters2DProvider::getGroundEntry, .switchShape = &Characters2DProvider::switchShapeEntry, .getBody = &Characters2DProvider::getBodyEntry, .configure = &Characters2DProvider::configureEntry, .configureRigid = &Characters2DProvider::configureRigidEntry, .getInstance = &Characters2DProvider::getInstanceEntry, .fromInstance = &Characters2DProvider::fromInstanceEntry};
        return table;
    }
};

} // namespace haylen::physics2d
