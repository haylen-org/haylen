// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `fe966c3d5b58da9473dd0fc3033b4b561f3c5d66099b185335fcd7ed404b3336`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/scenes/SceneClient.hpp"
#include "haylen/scenes/ScenesClient.hpp"
#include "haylen/scenes/TransitionClient.hpp"

namespace haylen::scenes {

// The base of an implementation of `haylen.scenes.Scenes`, whose object fills the table of the contract with the functions of the class.
class ScenesProvider {
  public:
    virtual ~ScenesProvider() = default;

    ScenesProvider(const ScenesProvider&) = delete;
    ScenesProvider& operator=(const ScenesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ScenesClient getClient() noexcept {
        return ScenesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ScenesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ScenesProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] ScenesClient getInner() const noexcept {
        return ScenesClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    [[nodiscard]] virtual HaylenHandle push(std::string_view type, const ScenesClient::Change& options) = 0;
    [[nodiscard]] virtual HaylenHandle replace(std::string_view type, const ScenesClient::Change& options) = 0;
    virtual void completeLoad(HaylenHandle scene) = 0;
    virtual void failLoad(HaylenHandle scene, std::string_view message) = 0;
    virtual void setLoadProgress(HaylenHandle scene, float value, std::string_view message) = 0;
    virtual void pop(const ScenesClient::Change& options) = 0;
    [[nodiscard]] virtual HaylenOwner getOwner(HaylenHandle scene) = 0;
    [[nodiscard]] virtual std::uint64_t getTree(HaylenHandle scene, std::uint32_t dimension) = 0;
    [[nodiscard]] virtual std::uint32_t getDepth() noexcept = 0;
    [[nodiscard]] virtual bool isTransitioning() noexcept = 0;
    virtual void pushScene(SceneClient scene, const ScenesClient::Change& options) = 0;
    virtual void replaceScene(SceneClient scene, const ScenesClient::Change& options) = 0;
    [[nodiscard]] virtual SceneClient makeScene(std::string_view type) = 0;
    [[nodiscard]] virtual SceneClient lendScene(HaylenHandle scene) = 0;
    [[nodiscard]] virtual ScenesClient::Description describe(SceneClient scene) = 0;
    virtual void popTo(std::uint32_t level, const ScenesClient::Change& options) = 0;
    virtual void preload(SceneClient scene, const ScenesClient::Change& options) = 0;
    virtual void cancelPreload(SceneClient scene) = 0;
    [[nodiscard]] virtual bool isPreloaded(SceneClient scene) = 0;
    virtual void clear() = 0;
    [[nodiscard]] virtual SceneClient getScene(std::uint32_t index) = 0;
    [[nodiscard]] virtual float getLoadingViewOpacity() noexcept = 0;
    [[nodiscard]] virtual TransitionClient makeEffect(std::string_view name, const ScenesClient::EffectOptions& options) = 0;

  protected:
    ScenesProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult pushEntry(void* self, HaylenString type, const HaylenScenesScenesChange* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScenesClient::kName, "push", {{options == nullptr ? nullptr : &options->header, HAYLEN_SCENES_SCENES_CHANGE_TYPE, "haylen.scenes.Scenes.Change"}}}, [&]() noexcept {
            if (options != nullptr && options->header.type == HAYLEN_SCENES_SCENES_CHANGE_TYPE) {
                haylen::core::ContractArguments::release<TransitionClient>(options->custom);
                haylen::core::ContractArguments::release(options->ended);
                static_cast<ScenesProvider*>(self)->releaseChain(options->header.next);
            }
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<ScenesProvider*>(self)->getKnownChains(), ScenesClient::kName, "push");
            haylen::core::ContractArguments::requireWholeOrNone<TransitionClient>(options->custom, ScenesClient::kName, "push", "options.custom");
            const auto optionsValue = ScenesClient::Change::fromC(*options);
            handed.pass();
            *result = static_cast<ScenesProvider*>(self)->push(haylen::core::ContractValues::fromC(type), optionsValue);
        });
        // clang-format on
    }

    static HaylenResult replaceEntry(void* self, HaylenString type, const HaylenScenesScenesChange* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScenesClient::kName, "replace", {{options == nullptr ? nullptr : &options->header, HAYLEN_SCENES_SCENES_CHANGE_TYPE, "haylen.scenes.Scenes.Change"}}}, [&]() noexcept {
            if (options != nullptr && options->header.type == HAYLEN_SCENES_SCENES_CHANGE_TYPE) {
                haylen::core::ContractArguments::release<TransitionClient>(options->custom);
                haylen::core::ContractArguments::release(options->ended);
                static_cast<ScenesProvider*>(self)->releaseChain(options->header.next);
            }
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<ScenesProvider*>(self)->getKnownChains(), ScenesClient::kName, "replace");
            haylen::core::ContractArguments::requireWholeOrNone<TransitionClient>(options->custom, ScenesClient::kName, "replace", "options.custom");
            const auto optionsValue = ScenesClient::Change::fromC(*options);
            handed.pass();
            *result = static_cast<ScenesProvider*>(self)->replace(haylen::core::ContractValues::fromC(type), optionsValue);
        });
        // clang-format on
    }

    static HaylenResult completeLoadEntry(void* self, HaylenHandle scene, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScenesClient::kName, "completeLoad", {}}, [&] { static_cast<ScenesProvider*>(self)->completeLoad(scene); });
    }

    static HaylenResult failLoadEntry(void* self, HaylenHandle scene, HaylenString message, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScenesClient::kName, "failLoad", {}}, [&] { static_cast<ScenesProvider*>(self)->failLoad(scene, haylen::core::ContractValues::fromC(message)); });
    }

    static HaylenResult setLoadProgressEntry(void* self, HaylenHandle scene, float value, HaylenString message, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScenesClient::kName, "setLoadProgress", {}}, [&] { static_cast<ScenesProvider*>(self)->setLoadProgress(scene, value, haylen::core::ContractValues::fromC(message)); });
    }

    static HaylenResult popEntry(void* self, const HaylenScenesScenesChange* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScenesClient::kName, "pop", {{options == nullptr ? nullptr : &options->header, HAYLEN_SCENES_SCENES_CHANGE_TYPE, "haylen.scenes.Scenes.Change"}}}, [&]() noexcept {
            if (options != nullptr && options->header.type == HAYLEN_SCENES_SCENES_CHANGE_TYPE) {
                haylen::core::ContractArguments::release<TransitionClient>(options->custom);
                haylen::core::ContractArguments::release(options->ended);
                static_cast<ScenesProvider*>(self)->releaseChain(options->header.next);
            }
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<ScenesProvider*>(self)->getKnownChains(), ScenesClient::kName, "pop");
            haylen::core::ContractArguments::requireWholeOrNone<TransitionClient>(options->custom, ScenesClient::kName, "pop", "options.custom");
            const auto optionsValue = ScenesClient::Change::fromC(*options);
            handed.pass();
            static_cast<ScenesProvider*>(self)->pop(optionsValue);
        });
        // clang-format on
    }

    static HaylenResult getOwnerEntry(void* self, HaylenHandle scene, HaylenOwner* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScenesClient::kName, "getOwner", {}}, [&] { *result = static_cast<ScenesProvider*>(self)->getOwner(scene); });
    }

    static HaylenResult getTreeEntry(void* self, HaylenHandle scene, uint32_t dimension, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScenesClient::kName, "getTree", {}}, [&] { *result = static_cast<ScenesProvider*>(self)->getTree(scene, dimension); });
    }

    static uint32_t getDepthEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ScenesClient::kName, "getDepth", {}}, [&]() noexcept { return static_cast<ScenesProvider*>(self)->getDepth(); });
    }

    static bool isTransitioningEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ScenesClient::kName, "isTransitioning", {}}, [&]() noexcept { return static_cast<ScenesProvider*>(self)->isTransitioning(); });
    }

    static HaylenResult pushSceneEntry(void* self, HaylenObject scene, const HaylenScenesScenesChange* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScenesClient::kName, "pushScene", {{options == nullptr ? nullptr : &options->header, HAYLEN_SCENES_SCENES_CHANGE_TYPE, "haylen.scenes.Scenes.Change"}}}, [&]() noexcept {
            haylen::core::ContractArguments::release<SceneClient>(scene);
            if (options != nullptr && options->header.type == HAYLEN_SCENES_SCENES_CHANGE_TYPE) {
                haylen::core::ContractArguments::release<TransitionClient>(options->custom);
                haylen::core::ContractArguments::release(options->ended);
                static_cast<ScenesProvider*>(self)->releaseChain(options->header.next);
            }
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<ScenesProvider*>(self)->getKnownChains(), ScenesClient::kName, "pushScene");
            haylen::core::ContractArguments::requireWhole<SceneClient>(scene, ScenesClient::kName, "pushScene", "scene");
            haylen::core::ContractArguments::requireWholeOrNone<TransitionClient>(options->custom, ScenesClient::kName, "pushScene", "options.custom");
            const auto optionsValue = ScenesClient::Change::fromC(*options);
            handed.pass();
            static_cast<ScenesProvider*>(self)->pushScene(SceneClient(scene), optionsValue);
        });
        // clang-format on
    }

    static HaylenResult replaceSceneEntry(void* self, HaylenObject scene, const HaylenScenesScenesChange* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScenesClient::kName, "replaceScene", {{options == nullptr ? nullptr : &options->header, HAYLEN_SCENES_SCENES_CHANGE_TYPE, "haylen.scenes.Scenes.Change"}}}, [&]() noexcept {
            haylen::core::ContractArguments::release<SceneClient>(scene);
            if (options != nullptr && options->header.type == HAYLEN_SCENES_SCENES_CHANGE_TYPE) {
                haylen::core::ContractArguments::release<TransitionClient>(options->custom);
                haylen::core::ContractArguments::release(options->ended);
                static_cast<ScenesProvider*>(self)->releaseChain(options->header.next);
            }
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<ScenesProvider*>(self)->getKnownChains(), ScenesClient::kName, "replaceScene");
            haylen::core::ContractArguments::requireWhole<SceneClient>(scene, ScenesClient::kName, "replaceScene", "scene");
            haylen::core::ContractArguments::requireWholeOrNone<TransitionClient>(options->custom, ScenesClient::kName, "replaceScene", "options.custom");
            const auto optionsValue = ScenesClient::Change::fromC(*options);
            handed.pass();
            static_cast<ScenesProvider*>(self)->replaceScene(SceneClient(scene), optionsValue);
        });
        // clang-format on
    }

    static HaylenResult makeSceneEntry(void* self, HaylenString type, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScenesClient::kName, "makeScene", {}}, [&] { *result = static_cast<ScenesProvider*>(self)->makeScene(haylen::core::ContractValues::fromC(type)).getObject(); });
    }

    static HaylenResult lendSceneEntry(void* self, HaylenHandle scene, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScenesClient::kName, "lendScene", {}}, [&] { *result = static_cast<ScenesProvider*>(self)->lendScene(scene).getObject(); });
    }

    static HaylenResult describeEntry(void* self, HaylenObject scene, HaylenScenesScenesDescription* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScenesClient::kName, "describe", {}}, [&] {
            haylen::core::ContractArguments::require(scene, ScenesClient::kName, "describe", "scene");
            *result = ScenesClient::Description::toC(static_cast<ScenesProvider*>(self)->describe(SceneClient(scene)));
        });
        // clang-format on
    }

    static HaylenResult popToEntry(void* self, uint32_t level, const HaylenScenesScenesChange* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScenesClient::kName, "popTo", {{options == nullptr ? nullptr : &options->header, HAYLEN_SCENES_SCENES_CHANGE_TYPE, "haylen.scenes.Scenes.Change"}}}, [&]() noexcept {
            if (options != nullptr && options->header.type == HAYLEN_SCENES_SCENES_CHANGE_TYPE) {
                haylen::core::ContractArguments::release<TransitionClient>(options->custom);
                haylen::core::ContractArguments::release(options->ended);
                static_cast<ScenesProvider*>(self)->releaseChain(options->header.next);
            }
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<ScenesProvider*>(self)->getKnownChains(), ScenesClient::kName, "popTo");
            haylen::core::ContractArguments::requireWholeOrNone<TransitionClient>(options->custom, ScenesClient::kName, "popTo", "options.custom");
            const auto optionsValue = ScenesClient::Change::fromC(*options);
            handed.pass();
            static_cast<ScenesProvider*>(self)->popTo(level, optionsValue);
        });
        // clang-format on
    }

    static HaylenResult preloadEntry(void* self, HaylenObject scene, const HaylenScenesScenesChange* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScenesClient::kName, "preload", {{options == nullptr ? nullptr : &options->header, HAYLEN_SCENES_SCENES_CHANGE_TYPE, "haylen.scenes.Scenes.Change"}}}, [&]() noexcept {
            haylen::core::ContractArguments::release<SceneClient>(scene);
            if (options != nullptr && options->header.type == HAYLEN_SCENES_SCENES_CHANGE_TYPE) {
                haylen::core::ContractArguments::release<TransitionClient>(options->custom);
                haylen::core::ContractArguments::release(options->ended);
                static_cast<ScenesProvider*>(self)->releaseChain(options->header.next);
            }
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<ScenesProvider*>(self)->getKnownChains(), ScenesClient::kName, "preload");
            haylen::core::ContractArguments::requireWhole<SceneClient>(scene, ScenesClient::kName, "preload", "scene");
            haylen::core::ContractArguments::requireWholeOrNone<TransitionClient>(options->custom, ScenesClient::kName, "preload", "options.custom");
            const auto optionsValue = ScenesClient::Change::fromC(*options);
            handed.pass();
            static_cast<ScenesProvider*>(self)->preload(SceneClient(scene), optionsValue);
        });
        // clang-format on
    }

    static HaylenResult cancelPreloadEntry(void* self, HaylenObject scene, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScenesClient::kName, "cancelPreload", {}}, [&] {
            haylen::core::ContractArguments::require(scene, ScenesClient::kName, "cancelPreload", "scene");
            static_cast<ScenesProvider*>(self)->cancelPreload(SceneClient(scene));
        });
        // clang-format on
    }

    static HaylenResult isPreloadedEntry(void* self, HaylenObject scene, bool* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScenesClient::kName, "isPreloaded", {}}, [&] {
            haylen::core::ContractArguments::require(scene, ScenesClient::kName, "isPreloaded", "scene");
            *result = static_cast<ScenesProvider*>(self)->isPreloaded(SceneClient(scene));
        });
        // clang-format on
    }

    static HaylenResult clearEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScenesClient::kName, "clear", {}}, [&] { static_cast<ScenesProvider*>(self)->clear(); });
    }

    static HaylenResult getSceneEntry(void* self, uint32_t index, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScenesClient::kName, "getScene", {}}, [&] { *result = static_cast<ScenesProvider*>(self)->getScene(index).getObject(); });
    }

    static float getLoadingViewOpacityEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ScenesClient::kName, "getLoadingViewOpacity", {}}, [&]() noexcept { return static_cast<ScenesProvider*>(self)->getLoadingViewOpacity(); });
    }

    static HaylenResult makeEffectEntry(void* self, HaylenString name, const HaylenScenesScenesEffectOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScenesClient::kName, "makeEffect", {{options == nullptr ? nullptr : &options->header, HAYLEN_SCENES_SCENES_EFFECT_OPTIONS_TYPE, "haylen.scenes.Scenes.EffectOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<ScenesProvider*>(self)->getKnownChains(), ScenesClient::kName, "makeEffect");
            *result = static_cast<ScenesProvider*>(self)->makeEffect(haylen::core::ContractValues::fromC(name), ScenesClient::EffectOptions::fromC(*options)).getObject();
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenScenesScenesTable& getTable() noexcept {
        static constexpr HaylenScenesScenesTable table{.push = &ScenesProvider::pushEntry, .replace = &ScenesProvider::replaceEntry, .completeLoad = &ScenesProvider::completeLoadEntry, .failLoad = &ScenesProvider::failLoadEntry, .setLoadProgress = &ScenesProvider::setLoadProgressEntry, .pop = &ScenesProvider::popEntry, .getOwner = &ScenesProvider::getOwnerEntry, .getTree = &ScenesProvider::getTreeEntry, .getDepth = &ScenesProvider::getDepthEntry, .isTransitioning = &ScenesProvider::isTransitioningEntry, .pushScene = &ScenesProvider::pushSceneEntry, .replaceScene = &ScenesProvider::replaceSceneEntry, .makeScene = &ScenesProvider::makeSceneEntry, .lendScene = &ScenesProvider::lendSceneEntry, .describe = &ScenesProvider::describeEntry, .popTo = &ScenesProvider::popToEntry, .preload = &ScenesProvider::preloadEntry, .cancelPreload = &ScenesProvider::cancelPreloadEntry, .isPreloaded = &ScenesProvider::isPreloadedEntry, .clear = &ScenesProvider::clearEntry, .getScene = &ScenesProvider::getSceneEntry, .getLoadingViewOpacity = &ScenesProvider::getLoadingViewOpacityEntry, .makeEffect = &ScenesProvider::makeEffectEntry};
        return table;
    }
};

} // namespace haylen::scenes
