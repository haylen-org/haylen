#include "scenes/ScenesPlugin.hpp"

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/core/SceneView.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/scenes/EffectsClient.hpp"
#include "haylen/scenes/SceneTypesClient.hpp"
#include "haylen/scenes/ScenesClient.hpp"
#include "haylen/scenes/ViewsClient.hpp"

namespace haylen::scenes {

void ScenesPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.scenes");
    definition.setName("Scenes");
    definition.provide(manager);
    definition.provide(ScenesClient::kName, scenesService.getObject());
    definition.provide(SceneTypesClient::kName, typesService.getObject());
    definition.provide(EffectsClient::kName, effectsService.getObject());
    definition.provide(ViewsClient::kName, viewsService.getObject());
    definition.require(graphics::Viewport::kService, viewportObject);
    definition.hook<&ScenesPlugin::followChange>(core::Stages::kPlatform);
    definition.hook<&ScenesPlugin::stepScenes>(core::Stages::kFixedUpdate, {.before = {"haylen.tweens", "haylen.lua"}, .after = {}});
    definition.hook<&ScenesPlugin::updateScenes>(core::Stages::kUpdate, {.before = {}, .after = {"haylen.lua"}});
    definition.hook<&ScenesPlugin::lateUpdateScenes>(core::Stages::kLateUpdate, {.before = {"haylen.lua"}, .after = {}});
    definition.hook<&ScenesPlugin::prepareViews>(core::Stages::kPrepareRender);
    definition.hook<&ScenesPlugin::renderScenes>(core::Stages::kRender, {.before = {"haylen.ui", "haylen.lua"}, .after = {}});
    definition.hook<&ScenesPlugin::renderInterfaces>(core::Stages::kUi, {.before = {"haylen.ui", "haylen.debug", "haylen.lua"}, .after = {}});
}

// The events of the scenes join the types of the engine before anything publishes them. The scenes hear a change of the game pause before the app does, and leave once the listeners of the app heard that the app stops, before the stop of the app.
void ScenesPlugin::start(core::Engine& engine) {
    core::SceneManager::addEvents(engine.getTypes());
    core::LifetimesService& owners = engine.getKernel().getLifetimes();
    manager.start(engine);
    typesService.start(core::Owners(engine.getKernel()));
    scenesService.start(engine, owners);
    effectsService.start(engine, owners);
    viewsService.start(engine);

    core::EventBus& events = engine.getEvents();
    const core::EventBus::Options first{.channel = {}, .priority = core::EventBus::kBeforeApp, .once = false, .owner = getLifetime(), .filter = {}};
    const core::EventBus::Options last{.channel = {}, .priority = core::EventBus::kAfterApp, .once = false, .owner = getLifetime(), .filter = {}};
    events.on<core::Engine::Paused>([this](const core::Engine::Paused&, core::EventBus::Event&) { manager.notifyPauseChange(true); }, first);
    events.on<core::Engine::Unpaused>([this](const core::Engine::Unpaused&, core::EventBus::Event&) { manager.notifyPauseChange(false); }, first);
    events.on<core::Engine::AppStopping>([this](const core::Engine::AppStopping&, core::EventBus::Event&) { manager.clear(); }, last);
}

// The scenes hold values of the scripts of the app, which they let go of before the plugin that runs the scripts closes their runtime, and nothing changes the stack once the app stopped.
void ScenesPlugin::stop(core::Engine&) {
    core::FailureList failures;
    failures.attempt([this] { manager.close(); });
    typesService.clear();
    effectsService.stop();
    failures.raise();
}

// A change plays on real time, so it asks for the frames of an app that redraws on change until it ends.
void ScenesPlugin::followChange(core::Engine& engine, const core::Plugin::StageContext&) {
    if (manager.isTransitioning()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

void ScenesPlugin::stepScenes(core::Engine& engine, const core::Plugin::StageContext&) {
    manager.fixedUpdate(engine.getClock());
}

void ScenesPlugin::updateScenes(core::Engine& engine, const core::Plugin::StageContext&) {
    manager.update(engine.getClock());
    scenesService.forgetEnded();
}

void ScenesPlugin::lateUpdateScenes(core::Engine& engine, const core::Plugin::StageContext&) {
    manager.lateUpdate(engine.getClock());
}

// The first scene that loads without a loading view leaves the screen to the clear color until it enters, so the frame stays incomplete.
void ScenesPlugin::prepareViews(core::Engine& engine, const core::Plugin::StageContext&) {
    manager.prepareViews();
    if (manager.empty() && manager.isTransitioning() && !manager.isLoadingViewShown()) {
        engine.getFrames().markIncomplete();
    }
}

// During a transition the last view draws the effect on the screen before its own scenes, and a plugin that provides the views shows the scenes in its current view.
void ScenesPlugin::renderScenes(core::Engine&, const core::Plugin::StageContext& context) {
    const core::SceneView* view = manager.findView(context.view->current);
    if (view == nullptr) {
        return;
    }

    if (view->effect) {
        manager.renderTransition(*view);
    }

    manager.render(*view);
}

void ScenesPlugin::renderInterfaces(core::Engine&, const core::Plugin::StageContext& context) {
    if (const core::SceneView* view = manager.findView(context.view->current)) {
        manager.ui(*view);
    }
}

} // namespace haylen::scenes
