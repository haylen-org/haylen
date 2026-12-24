#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/EasingRegistry.hpp"
#include "haylen/core/LoadingView.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/SlotMap.hpp"
#include "haylen/core/TransitionEffect.hpp"
#include "haylen/math/EasingCurve.hpp"
#include "haylen/scenes/SceneClient.hpp"
#include "haylen/scenes/SceneObject.hpp"
#include "haylen/scenes/ScenesClient.hpp"
#include "haylen/scenes/ScenesProvider.hpp"
#include "haylen/scenes/TransitionClient.hpp"
#include "scenes/ContractTransition.hpp"
#include "scenes/PluginScene.hpp"
#include "scenes/SceneTypesService.hpp"

namespace haylen::core {
class Engine;
class LifetimesService;
} // namespace haylen::core

namespace haylen::scenes {

// The provider of `haylen.scenes.Scenes`, which changes the stack of the scenes plugin with scenes of the types that plugins added and with the scenes that the engine lends, such as those of scripts, and plays the transitions and loading views of plugins as those of the engine. It refuses a scene of another implementation with `unsupported`, since the engine runs only scenes of its own. A change keeps its callback until it ends or its owner ends, and the handle of a scene goes stale once the scene left the stack and unloaded.
class ScenesService final : public ScenesProvider {
  public:
    ScenesService(core::SceneManager& manager, const SceneTypesService& sceneTypes) : stack(manager), types(sceneTypes) {}

    // Takes the engine, whose easing curves the transitions ease with and in whose frames they draw, and the owners of the kernel once the engine starts the plugin.
    void start(core::Engine& owner, core::LifetimesService& owners) noexcept {
        engine = &owner;
        lifetimes = &owners;
    }

    [[nodiscard]] HaylenHandle push(std::string_view type, const ScenesClient::Change& options) override;
    [[nodiscard]] HaylenHandle replace(std::string_view type, const ScenesClient::Change& options) override;
    void completeLoad(HaylenHandle scene) override;
    void failLoad(HaylenHandle scene, std::string_view message) override;
    void setLoadProgress(HaylenHandle scene, float value, std::string_view message) override;
    void pop(const ScenesClient::Change& options) override;
    [[nodiscard]] HaylenOwner getOwner(HaylenHandle scene) override;
    [[nodiscard]] std::uint64_t getTree(HaylenHandle scene, std::uint32_t dimension) override;
    [[nodiscard]] std::uint32_t getDepth() noexcept override;
    [[nodiscard]] bool isTransitioning() noexcept override;
    void pushScene(SceneClient scene, const ScenesClient::Change& options) override;
    void replaceScene(SceneClient scene, const ScenesClient::Change& options) override;
    [[nodiscard]] SceneClient makeScene(std::string_view type) override;
    [[nodiscard]] SceneClient lendScene(HaylenHandle scene) override;
    [[nodiscard]] ScenesClient::Description describe(SceneClient scene) override;
    void popTo(std::uint32_t level, const ScenesClient::Change& options) override;
    void preload(SceneClient scene, const ScenesClient::Change& options) override;
    void cancelPreload(SceneClient scene) override;
    [[nodiscard]] bool isPreloaded(SceneClient scene) override;
    void clear() override;
    [[nodiscard]] SceneClient getScene(std::uint32_t index) override;
    [[nodiscard]] float getLoadingViewOpacity() noexcept override;
    [[nodiscard]] TransitionClient makeEffect(std::string_view name, const ScenesClient::EffectOptions& options) override;

    [[nodiscard]] std::span<const std::uint64_t> getKnownChains() const noexcept override {
        return kChains;
    }

    // Forgets the scenes that left, so their handles go stale.
    void forgetEnded();

  private:
    // Returns the scene of the handle that a change gave. Throws `core::ContractError` with `HAYLEN_RESULT_STALE` once it left the stack and unloaded.
    [[nodiscard]] std::shared_ptr<PluginScene> requireMade(HaylenHandle scene) const;

    // The objects that a call lends, which the service takes over before anything of the call can fail. A transition of a plugin comes in `built`, since a change asks it what it needs once it holds its callback.
    struct Lent {
        std::shared_ptr<core::TransitionEffect> effect;
        std::shared_ptr<ContractTransition> built;
        math::EasingCurve curve;
        std::shared_ptr<core::LoadingView> view;
        bool custom = false;
        bool missing = false;
        bool foreign = false;
    };

    static constexpr std::string_view kForeignScene = "The scenes of the engine run only scenes that the engine made. Add a type of scene with \"SceneTypes.add\" and make the scene with \"push\" or \"makeScene\".";
    static constexpr std::array<std::uint64_t, 1> kChains{HAYLEN_SCENES_SCENES_LOADING_TYPE};

    // Takes the scene back, or returns null for a missing scene or a scene of another implementation, and releases the object of a scene that is there.
    [[nodiscard]] static std::shared_ptr<core::Scene> takeScene(SceneClient scene) noexcept;

    // Returns the scene of the engine behind an object, which stays with the caller.
    [[nodiscard]] static std::shared_ptr<core::Scene> requireScene(SceneClient scene);

    // Takes over the custom transition and the loading view of a change, and releases the objects of those that the engine lent.
    [[nodiscard]] Lent take(const ScenesClient::Change& options) const;

    [[nodiscard]] std::shared_ptr<PluginScene> makePluginScene(std::string_view type);
    [[nodiscard]] core::SceneManager::Transition toTransition(const ScenesClient::Change& options, Lent& lent) const;
    [[nodiscard]] core::SceneManager::Completion toCompletion(const ScenesClient::Change& options) const;
    [[nodiscard]] core::SceneManager::Options toOptions(const ScenesClient::Change& options, Lent lent) const;

    core::SceneManager& stack;
    const SceneTypesService& types;
    core::Engine* engine = nullptr;
    core::LifetimesService* lifetimes = nullptr;
    core::EasingRegistry standardCurves;
    core::SlotMap<std::weak_ptr<PluginScene>> made;
    std::shared_ptr<SceneObject::Spares> lentScenes = std::make_shared<SceneObject::Spares>();

    // The texts of the last description, which its reader copies before the next one.
    std::string describedName;
    std::string describedMessage;
};

} // namespace haylen::scenes
