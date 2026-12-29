#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/core/SceneLoad.hpp"
#include "haylen/scenes/SceneTypeClient.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::scenes {

// A scene of a type that a plugin added through `haylen.scenes.SceneTypes`, which hands every hook of the scene to the object of the type with the handle of the scene. The scene keeps an owner of the contract from its creation until it unloads, which the plugin reads with `haylen.scenes.Scenes.getOwner`, and takes a new one when it loads again. A load that goes on after its hook ends through `completeLoad` or `failLoad`.
class PluginScene final : public core::Scene {
  public:
    PluginScene(std::string typeName, SceneTypeClient sceneType, HaylenHandle scene, core::LifetimesService& owners);
    ~PluginScene() override;

    PluginScene(const PluginScene&) = delete;
    PluginScene& operator=(const PluginScene&) = delete;

    [[nodiscard]] std::string getName() const override {
        return name;
    }

    [[nodiscard]] HaylenHandle getHandle() const noexcept {
        return handle;
    }

    // The owner of what the scene registers, or 0 while the scene is unloaded.
    [[nodiscard]] HaylenOwner getOwner() const noexcept {
        return owner;
    }

    // Ends the load that goes on, or fails it with the sentence that says why. Both throw `core::ContractError` with `HAYLEN_RESULT_INVALID` when no load of the scene goes on.
    void completeLoad();
    void failLoad(std::string_view message);

    // Tells how far the running load is. Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` when the scene does not load.
    void setLoadProgress(float value, std::string_view message);

    void load(core::Engine& engine, core::SceneLoad& context) override;
    void enter(core::Engine& engine, const core::Variant& parameters) override;
    void enterTransitionFinished(core::Engine& engine) override;
    void exitTransitionStarted(core::Engine& engine) override;
    void exit(core::Engine& engine) override;
    void unload(core::Engine& engine) override;
    void covered(core::Engine& engine) override;
    void uncovered(core::Engine& engine) override;
    void paused(core::Engine& engine) override;
    void unpaused(core::Engine& engine) override;
    void fixedUpdate(core::Engine& engine, float stepSeconds) override;
    void update(core::Engine& engine, float deltaSeconds) override;
    void lateUpdate(core::Engine& engine, float deltaSeconds) override;
    void render(core::Engine& engine) override;
    void ui(core::Engine& engine) override;
    [[nodiscard]] bool isTransparent() const override;
    [[nodiscard]] core::ProcessMode getProcessMode() const override;

  private:
    // Takes the hold of the load that goes on, which the caller ends.
    [[nodiscard]] core::SceneLoad::Deferral takeRunningLoad();

    std::string name;
    SceneTypeClient type;
    HaylenHandle handle;
    core::LifetimesService& lifetimes;
    HaylenOwner owner;

    // The load of the scene, and the hold that keeps it open after the hook until the plugin ends it.
    std::weak_ptr<core::SceneLoad> running;
    std::optional<core::SceneLoad::Deferral> held;
};

} // namespace haylen::scenes
