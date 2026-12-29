// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `d2f120ee3e8991247de1e80b33fca54c77dded385558126cb2175e63e82f0a9b`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/ProcessMode.hpp"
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

    [[nodiscard]] virtual bool load(HaylenHandle /*scene*/, const haylen::core::Variant& /*parameters*/) {
        return false;
    }
    virtual void enter(HaylenHandle /*scene*/, const haylen::core::Variant& /*parameters*/) {}
    virtual void enterTransitionFinished(HaylenHandle /*scene*/) {}
    virtual void exitTransitionStarted(HaylenHandle /*scene*/) {}
    virtual void exit(HaylenHandle /*scene*/) {}
    virtual void unload(HaylenHandle /*scene*/) {}
    virtual void covered(HaylenHandle /*scene*/) {}
    virtual void uncovered(HaylenHandle /*scene*/) {}
    virtual void paused(HaylenHandle /*scene*/) {}
    virtual void unpaused(HaylenHandle /*scene*/) {}
    virtual void fixedUpdate(HaylenHandle /*scene*/, float /*step*/) {}
    virtual void update(HaylenHandle /*scene*/, float /*delta*/) {}
    virtual void lateUpdate(HaylenHandle /*scene*/, float /*delta*/) {}
    virtual void render(HaylenHandle /*scene*/) {}
    virtual void ui(HaylenHandle /*scene*/) {}
    [[nodiscard]] virtual bool isTransparent(HaylenHandle /*scene*/) {
        return false;
    }
    [[nodiscard]] virtual haylen::core::ProcessMode getProcessMode(HaylenHandle /*scene*/) {
        return haylen::core::ProcessMode::Inherit;
    }

  protected:
    SceneTypeProvider() = default;

  private:
    static HaylenResult loadEntry(void* self, HaylenHandle scene, HaylenVariant parameters, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SceneTypeClient::kName, "load", {}}, [&] { *result = static_cast<SceneTypeProvider*>(self)->load(scene, haylen::core::ContractValues::fromC(parameters)); });
    }

    static HaylenResult enterEntry(void* self, HaylenHandle scene, HaylenVariant parameters, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SceneTypeClient::kName, "enter", {}}, [&] { static_cast<SceneTypeProvider*>(self)->enter(scene, haylen::core::ContractValues::fromC(parameters)); });
    }

    static HaylenResult enterTransitionFinishedEntry(void* self, HaylenHandle scene, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SceneTypeClient::kName, "enterTransitionFinished", {}}, [&] { static_cast<SceneTypeProvider*>(self)->enterTransitionFinished(scene); });
    }

    static HaylenResult exitTransitionStartedEntry(void* self, HaylenHandle scene, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SceneTypeClient::kName, "exitTransitionStarted", {}}, [&] { static_cast<SceneTypeProvider*>(self)->exitTransitionStarted(scene); });
    }

    static HaylenResult exitEntry(void* self, HaylenHandle scene, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SceneTypeClient::kName, "exit", {}}, [&] { static_cast<SceneTypeProvider*>(self)->exit(scene); });
    }

    static HaylenResult unloadEntry(void* self, HaylenHandle scene, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SceneTypeClient::kName, "unload", {}}, [&] { static_cast<SceneTypeProvider*>(self)->unload(scene); });
    }

    static HaylenResult coveredEntry(void* self, HaylenHandle scene, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SceneTypeClient::kName, "covered", {}}, [&] { static_cast<SceneTypeProvider*>(self)->covered(scene); });
    }

    static HaylenResult uncoveredEntry(void* self, HaylenHandle scene, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SceneTypeClient::kName, "uncovered", {}}, [&] { static_cast<SceneTypeProvider*>(self)->uncovered(scene); });
    }

    static HaylenResult pausedEntry(void* self, HaylenHandle scene, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SceneTypeClient::kName, "paused", {}}, [&] { static_cast<SceneTypeProvider*>(self)->paused(scene); });
    }

    static HaylenResult unpausedEntry(void* self, HaylenHandle scene, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SceneTypeClient::kName, "unpaused", {}}, [&] { static_cast<SceneTypeProvider*>(self)->unpaused(scene); });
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

    static HaylenResult isTransparentEntry(void* self, HaylenHandle scene, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SceneTypeClient::kName, "isTransparent", {}}, [&] { *result = static_cast<SceneTypeProvider*>(self)->isTransparent(scene); });
    }

    static HaylenResult getProcessModeEntry(void* self, HaylenHandle scene, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SceneTypeClient::kName, "getProcessMode", {}}, [&] { *result = static_cast<std::uint32_t>(static_cast<SceneTypeProvider*>(self)->getProcessMode(scene)); });
    }

    [[nodiscard]] static const HaylenScenesSceneTypeTable& getTable() noexcept {
        static constexpr HaylenScenesSceneTypeTable table{.load = &SceneTypeProvider::loadEntry, .enter = &SceneTypeProvider::enterEntry, .enterTransitionFinished = &SceneTypeProvider::enterTransitionFinishedEntry, .exitTransitionStarted = &SceneTypeProvider::exitTransitionStartedEntry, .exit = &SceneTypeProvider::exitEntry, .unload = &SceneTypeProvider::unloadEntry, .covered = &SceneTypeProvider::coveredEntry, .uncovered = &SceneTypeProvider::uncoveredEntry, .paused = &SceneTypeProvider::pausedEntry, .unpaused = &SceneTypeProvider::unpausedEntry, .fixedUpdate = &SceneTypeProvider::fixedUpdateEntry, .update = &SceneTypeProvider::updateEntry, .lateUpdate = &SceneTypeProvider::lateUpdateEntry, .render = &SceneTypeProvider::renderEntry, .ui = &SceneTypeProvider::uiEntry, .isTransparent = &SceneTypeProvider::isTransparentEntry, .getProcessMode = &SceneTypeProvider::getProcessModeEntry};
        return table;
    }
};

} // namespace haylen::scenes
