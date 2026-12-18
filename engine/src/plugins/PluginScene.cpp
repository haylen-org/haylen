#include "plugins/PluginScene.hpp"

#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/SceneLoad.hpp"

namespace haylen::plugins {

PluginScene::PluginScene(std::string typeName, scenes::SceneTypeClient sceneType, HaylenHandle scene, core::LifetimesService& owners) : name(std::move(typeName)), type(sceneType), handle(scene), lifetimes(owners), owner(owners.create({.parent = 0, .next = nullptr})) {}

PluginScene::~PluginScene() {
    lifetimes.end(owner);
}

void PluginScene::load(core::Engine&, core::SceneLoad& context) {
    type.load(handle, context.getParameters());
}

void PluginScene::enter(core::Engine&, const core::Variant& parameters) {
    type.enter(handle, parameters);
}

void PluginScene::exit(core::Engine&) {
    type.exit(handle);
}

// The owner ends once the hook returned, also when it failed, so what the scene registered goes with it.
void PluginScene::unload(core::Engine&) {
    try {
        type.unload(handle);
    } catch (...) {
        lifetimes.end(owner);
        throw;
    }

    lifetimes.end(owner);
}

void PluginScene::pause(core::Engine&) {
    type.pause(handle);
}

void PluginScene::resume(core::Engine&) {
    type.resume(handle);
}

void PluginScene::fixedUpdate(core::Engine&, float stepSeconds) {
    type.fixedUpdate(handle, stepSeconds);
}

void PluginScene::update(core::Engine&, float deltaSeconds) {
    type.update(handle, deltaSeconds);
}

void PluginScene::lateUpdate(core::Engine&, float deltaSeconds) {
    type.lateUpdate(handle, deltaSeconds);
}

void PluginScene::render(core::Engine&) {
    type.render(handle);
}

void PluginScene::ui(core::Engine&) {
    type.ui(handle);
}

} // namespace haylen::plugins
