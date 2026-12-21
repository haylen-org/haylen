#include "xr/XrPlugin.hpp"

#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/xr/RuntimesClient.hpp"

namespace haylen::xr {

void XrPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.xr");
    definition.setName("XR");
    definition.provide(xr);
    definition.provide(RuntimesClient::kName, xr.getObject());
    definition.require(core::LifetimesClient::kName, lifetimesObject);
    definition.hook<&XrPlugin::followRuntimes>(core::Stages::kPlatform);
    definition.hook<&XrPlugin::beginFrames>(core::Stages::kPreUpdate);
    definition.hook<&XrPlugin::endFrames>(core::Stages::kEndFrame);
}

void XrPlugin::start(core::Engine& engine) {
    xr.start(engine, core::LifetimesClient(lifetimesObject));
    inlineRuntime = std::make_unique<InlineRuntime>(engine);
    inlineHandle = xr.add(inlineRuntime->getClient(), 0);
}

void XrPlugin::stop(core::Engine&) {
    xr.remove(std::exchange(inlineHandle, 0));
    xr.stop();
    inlineRuntime.reset();
}

// A session moves by itself, so the engine plays every frame while one is open, also in an app that redraws only on change.
void XrPlugin::followRuntimes(core::Engine& engine, const core::Plugin::StageContext& context) {
    inlineRuntime->update(context.delta);
    xr.collect();
    if (!xr.getSessions().empty()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

void XrPlugin::beginFrames(core::Engine&, const core::Plugin::StageContext&) {
    xr.beginFrames();
}

void XrPlugin::endFrames(core::Engine&, const core::Plugin::StageContext&) {
    xr.endFrames();
}

} // namespace haylen::xr
