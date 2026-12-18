#include "plugins/TimersPlugin.hpp"

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/timers/TimersClient.hpp"

namespace haylen::plugins {

void TimersPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.timers");
    definition.setName("Timers");
    definition.provide(scheduler);
    definition.provide(timers::TimersClient::kName, service.getObject());
    definition.hook<&TimersPlugin::countTime>(core::Stages::kPlatform);
    definition.hook<&TimersPlugin::fireTimers>(core::Stages::kUpdate);
}

void TimersPlugin::start(core::Engine& engine) {
    service.start(engine.getKernel().getLifetimes());
}

void TimersPlugin::stop(core::Engine&) {
    scheduler.close();
}

// The time of an error screen counts for no timer, so the app that a fix resumes finds its timers where they stood.
void TimersPlugin::countTime(core::Engine& engine, const core::Plugin::StageContext&) {
    if (engine.getError() != nullptr) {
        return;
    }

    if (scheduler.count(engine.getClock())) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

void TimersPlugin::fireTimers(core::Engine& engine, const core::Plugin::StageContext&) {
    scheduler.fire(engine.getClock());
    service.forgetEnded();
}

} // namespace haylen::plugins
