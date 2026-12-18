#pragma once

#include <cstdint>
#include <memory>
#include <string_view>
#include <unordered_map>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/EasingRegistry.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/scenes/ScenesClient.hpp"
#include "haylen/scenes/ScenesProvider.hpp"
#include "plugins/PluginScene.hpp"
#include "plugins/SceneTypesService.hpp"

namespace haylen::core {
class Engine;
class LifetimesService;
} // namespace haylen::core

namespace haylen::plugins {

// The provider of `haylen.scenes.Scenes`, which changes the stack of the scenes plugin with scenes of the types that plugins added. A change keeps its callback until it ends or its owner ends, and the handle of a scene goes stale once the scene left the stack and unloaded.
class ScenesService final : public scenes::ScenesProvider {
  public:
    ScenesService(core::SceneManager& manager, const SceneTypesService& sceneTypes) noexcept : stack(manager), types(sceneTypes) {}

    // Takes the engine, whose easing curves the transitions ease with, and the owners of the kernel once the engine starts the plugin.
    void start(const core::Engine& owner, core::LifetimesService& owners) noexcept {
        engine = &owner;
        lifetimes = &owners;
    }

    [[nodiscard]] HaylenHandle push(std::string_view type, const scenes::ScenesClient::Change& options) override;
    [[nodiscard]] HaylenHandle replace(std::string_view type, const scenes::ScenesClient::Change& options) override;
    void pop(const scenes::ScenesClient::Change& options) override;
    [[nodiscard]] HaylenOwner getOwner(HaylenHandle scene) override;
    [[nodiscard]] std::uint32_t getDepth() noexcept override;
    [[nodiscard]] bool isTransitioning() noexcept override;

    // Forgets the scenes that left, so their handles go stale.
    void forgetEnded();

  private:
    [[nodiscard]] std::shared_ptr<PluginScene> makeScene(std::string_view type);
    [[nodiscard]] core::SceneManager::Transition toTransition(const scenes::ScenesClient::Change& options) const;
    [[nodiscard]] core::SceneManager::Completion toCompletion(const scenes::ScenesClient::Change& options) const;
    [[nodiscard]] core::SceneManager::Options toOptions(const scenes::ScenesClient::Change& options) const;

    core::SceneManager& stack;
    const SceneTypesService& types;
    const core::Engine* engine = nullptr;
    core::LifetimesService* lifetimes = nullptr;
    core::EasingRegistry standardCurves;
    std::unordered_map<HaylenHandle, std::weak_ptr<PluginScene>> made;
    HaylenHandle next = 1;
};

} // namespace haylen::plugins
