#pragma once

#include <string>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Scene.hpp"
#include "haylen/scenes/SceneTypeClient.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::scenes {

// A scene of a type that a plugin added through `haylen.scenes.SceneTypes`, which hands every hook of the scene to the object of the type with the handle of the scene. The scene keeps an owner of the contract from its creation until it unloads, which the plugin reads with `haylen.scenes.Scenes.getOwner`, and takes a new one when it loads again.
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

    void load(core::Engine& engine, core::SceneLoad& context) override;
    void enter(core::Engine& engine, const core::Variant& parameters) override;
    void exit(core::Engine& engine) override;
    void unload(core::Engine& engine) override;
    void pause(core::Engine& engine) override;
    void resume(core::Engine& engine) override;
    void fixedUpdate(core::Engine& engine, float stepSeconds) override;
    void update(core::Engine& engine, float deltaSeconds) override;
    void lateUpdate(core::Engine& engine, float deltaSeconds) override;
    void render(core::Engine& engine) override;
    void ui(core::Engine& engine) override;

  private:
    std::string name;
    SceneTypeClient type;
    HaylenHandle handle;
    core::LifetimesService& lifetimes;
    HaylenOwner owner;
};

} // namespace haylen::scenes
