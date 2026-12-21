// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `77cf7f410a4b8ed952c245b54e8dc7cce0536bcf14c0f1a59c8491804ba69705`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/scenes/SceneTypeClient.hpp"

namespace haylen::scenes {

// The base of an implementation of `haylen.scenes.SceneType`, whose object fills the table of the contract with the functions of the class.
class SceneTypeProvider {
  public:
    virtual ~SceneTypeProvider() = default;

    SceneTypeProvider(const SceneTypeProvider&) = delete;
    SceneTypeProvider& operator=(const SceneTypeProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SceneTypeClient getClient() noexcept {
        return SceneTypeClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SceneTypeProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SceneTypeProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void load(HaylenHandle scene, const haylen::core::Variant& parameters) = 0;
    virtual void enter(HaylenHandle scene, const haylen::core::Variant& parameters) = 0;
    virtual void exit(HaylenHandle scene) = 0;
    virtual void unload(HaylenHandle scene) = 0;
    virtual void pause(HaylenHandle scene) = 0;
    virtual void resume(HaylenHandle scene) = 0;
    virtual void fixedUpdate(HaylenHandle scene, float step) = 0;
    virtual void update(HaylenHandle scene, float delta) = 0;
    virtual void lateUpdate(HaylenHandle scene, float delta) = 0;
    virtual void render(HaylenHandle scene) = 0;
    virtual void ui(HaylenHandle scene) = 0;

  protected:
    SceneTypeProvider() = default;

  private:
    static HaylenResult loadEntry(void* self, HaylenHandle scene, HaylenVariant parameters, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SceneTypeClient::kName, "load", {}}, [&] { static_cast<SceneTypeProvider*>(self)->load(scene, haylen::core::ContractValues::fromC(parameters)); });
    }

    static HaylenResult enterEntry(void* self, HaylenHandle scene, HaylenVariant parameters, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SceneTypeClient::kName, "enter", {}}, [&] { static_cast<SceneTypeProvider*>(self)->enter(scene, haylen::core::ContractValues::fromC(parameters)); });
    }

    static HaylenResult exitEntry(void* self, HaylenHandle scene, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SceneTypeClient::kName, "exit", {}}, [&] { static_cast<SceneTypeProvider*>(self)->exit(scene); });
    }

    static HaylenResult unloadEntry(void* self, HaylenHandle scene, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SceneTypeClient::kName, "unload", {}}, [&] { static_cast<SceneTypeProvider*>(self)->unload(scene); });
    }

    static HaylenResult pauseEntry(void* self, HaylenHandle scene, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SceneTypeClient::kName, "pause", {}}, [&] { static_cast<SceneTypeProvider*>(self)->pause(scene); });
    }

    static HaylenResult resumeEntry(void* self, HaylenHandle scene, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SceneTypeClient::kName, "resume", {}}, [&] { static_cast<SceneTypeProvider*>(self)->resume(scene); });
    }

    static HaylenResult fixedUpdateEntry(void* self, HaylenHandle scene, float step, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SceneTypeClient::kName, "fixedUpdate", {}}, [&] { static_cast<SceneTypeProvider*>(self)->fixedUpdate(scene, step); });
    }

    static HaylenResult updateEntry(void* self, HaylenHandle scene, float delta, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SceneTypeClient::kName, "update", {}}, [&] { static_cast<SceneTypeProvider*>(self)->update(scene, delta); });
    }

    static HaylenResult lateUpdateEntry(void* self, HaylenHandle scene, float delta, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SceneTypeClient::kName, "lateUpdate", {}}, [&] { static_cast<SceneTypeProvider*>(self)->lateUpdate(scene, delta); });
    }

    static HaylenResult renderEntry(void* self, HaylenHandle scene, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SceneTypeClient::kName, "render", {}}, [&] { static_cast<SceneTypeProvider*>(self)->render(scene); });
    }

    static HaylenResult uiEntry(void* self, HaylenHandle scene, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SceneTypeClient::kName, "ui", {}}, [&] { static_cast<SceneTypeProvider*>(self)->ui(scene); });
    }

    [[nodiscard]] static const HaylenScenesSceneTypeTable& getTable() noexcept {
        static constexpr HaylenScenesSceneTypeTable table{.load = &SceneTypeProvider::loadEntry, .enter = &SceneTypeProvider::enterEntry, .exit = &SceneTypeProvider::exitEntry, .unload = &SceneTypeProvider::unloadEntry, .pause = &SceneTypeProvider::pauseEntry, .resume = &SceneTypeProvider::resumeEntry, .fixedUpdate = &SceneTypeProvider::fixedUpdateEntry, .update = &SceneTypeProvider::updateEntry, .lateUpdate = &SceneTypeProvider::lateUpdateEntry, .render = &SceneTypeProvider::renderEntry, .ui = &SceneTypeProvider::uiEntry};
        return table;
    }
};

} // namespace haylen::scenes
