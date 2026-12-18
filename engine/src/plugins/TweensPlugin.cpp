#include "plugins/TweensPlugin.hpp"

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "haylen/tweens/EasingsClient.hpp"
#include "haylen/tweens/TweensClient.hpp"

namespace haylen::plugins {

void TweensPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.tweens");
    definition.setName("Tweens");
    definition.provide(manager);
    definition.provide(curves);
    definition.provide(tweens::TweensClient::kName, tweensService.getObject());
    definition.provide(tweens::EasingsClient::kName, easingsService.getObject());
    definition.hook<&TweensPlugin::followSystem>(core::Stages::kPlatform);
    definition.hook<&TweensPlugin::stepTweens>(core::Stages::kFixedUpdate);
    definition.hook<&TweensPlugin::updateTweens>(core::Stages::kUpdate);
}

void TweensPlugin::start(core::Engine& engine) {
    const core::LifetimesService& owners = engine.getKernel().getLifetimes();
    tweensService.start(engine.getTypes(), owners);
    easingsService.start(owners);
}

// The tweens hold values of the scripts of the app, which they let go of before the plugin that runs the scripts closes their runtime, and nothing plays a tween once the app stopped.
void TweensPlugin::stop(core::Engine&) {
    manager.close();
    curves.clear();
}

// A halted app lets no time pass, so its tweens ask for no frame.
void TweensPlugin::followSystem(core::Engine& engine, const core::Plugin::StageContext&) {
    manager.setReducedMotion(engine.getAccessibility().getSettings().reducedMotion);
    if (!engine.isHalted() && manager.isAnimating(engine.getClock())) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

void TweensPlugin::stepTweens(core::Engine& engine, const core::Plugin::StageContext&) {
    manager.fixedUpdate(engine.getClock());
}

void TweensPlugin::updateTweens(core::Engine& engine, const core::Plugin::StageContext&) {
    manager.update(engine.getClock());
    tweensService.forgetEnded();
}

} // namespace haylen::plugins
