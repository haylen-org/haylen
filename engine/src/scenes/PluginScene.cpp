#include "scenes/PluginScene.hpp"

#include <format>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/AppError.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::scenes {

PluginScene::PluginScene(std::string typeName, SceneTypeClient sceneType, HaylenHandle scene, core::LifetimesService& owners) : name(std::move(typeName)), type(sceneType), handle(scene), lifetimes(owners), owner(owners.create({.parent = 0, .next = nullptr})) {}

PluginScene::~PluginScene() {
    lifetimes.end(owner);
}

// A scene that unloaded and loads again owns what it registers through a new owner.
void PluginScene::load(core::Engine&, core::SceneLoad& context) {
    if (owner == 0) {
        owner = lifetimes.create({.parent = 0, .next = nullptr});
    }

    running = context.weak_from_this();
    held = context.defer();
    bool continues = false;
    try {
        continues = type.load(handle, context.getParameters());
    } catch (...) {
        held.reset();
        throw;
    }

    // The hook may have ended the load itself before it returned.
    if (!continues && held) {
        std::exchange(held, std::nullopt)->complete();
    }
}

core::SceneLoad::Deferral PluginScene::takeRunningLoad() {
    const std::shared_ptr<core::SceneLoad> open = running.lock();
    if (!held || !open || open->isOver()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("No load of the scene \"{}\" goes on. The \"load\" of its type answers whether it goes on after the call, and one call of \"completeLoad\" or \"failLoad\" ends it.", name));
    }

    core::SceneLoad::Deferral hold = std::move(*held);
    held.reset();
    return hold;
}

void PluginScene::completeLoad() {
    takeRunningLoad().complete();
}

void PluginScene::failLoad(std::string_view message) {
    takeRunningLoad().fail(core::AppError(std::string(message)));
}

void PluginScene::setLoadProgress(float value, std::string_view message) {
    const std::shared_ptr<core::SceneLoad> open = running.lock();
    if (!open || open->isOver()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The scene \"{}\" does not load now, so it has no progress to tell.", name));
    }

    if (!(value >= 0.0F && value <= 1.0F)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The progress of a load runs from 0 to 1.");
    }

    open->setProgress(value, std::string(message));
}

void PluginScene::enter(core::Engine&, const core::Variant& parameters) {
    type.enter(handle, parameters);
}

void PluginScene::enterTransitionFinished(core::Engine&) {
    type.enterTransitionFinished(handle);
}

void PluginScene::exitTransitionStarted(core::Engine&) {
    type.exitTransitionStarted(handle);
}

void PluginScene::exit(core::Engine&) {
    type.exit(handle);
}

// The owner ends once the hook returned, also when it failed, so what the scene registered goes with it.
void PluginScene::unload(core::Engine&) {
    held.reset();
    try {
        type.unload(handle);
    } catch (...) {
        lifetimes.end(std::exchange(owner, 0));
        throw;
    }

    lifetimes.end(std::exchange(owner, 0));
}

void PluginScene::covered(core::Engine&) {
    type.covered(handle);
}

void PluginScene::uncovered(core::Engine&) {
    type.uncovered(handle);
}

void PluginScene::paused(core::Engine&) {
    type.paused(handle);
}

void PluginScene::unpaused(core::Engine&) {
    type.unpaused(handle);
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

bool PluginScene::isTransparent() const {
    return type.isTransparent(handle);
}

core::ProcessMode PluginScene::getProcessMode() const {
    return core::ContractEnums::check(type.getProcessMode(handle), "process mode of a scene");
}

} // namespace haylen::scenes
