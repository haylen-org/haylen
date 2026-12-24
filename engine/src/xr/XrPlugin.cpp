#include "xr/XrPlugin.hpp"

#include <memory>
#include <string>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/input/DevicesClient.hpp"
#include "haylen/ui/ComponentRegistry.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/xr/ExtensionsClient.hpp"
#include "haylen/xr/RuntimesClient.hpp"
#include "haylen/xr/SessionsClient.hpp"
#include "haylen/xr/SystemRuntimeClient.hpp"
#include "xr/SessionButton.hpp"

namespace haylen::xr {

void XrPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.xr");
    definition.setName("XR");
    definition.provide(xr);
    definition.provide(RuntimesClient::kName, xr.getObject());
    definition.provide(ExtensionsClient::kName, xr.getExtensions().getObject());
    definition.provide(SessionsClient::kName, sessionsService.getObject());
    definition.require(core::LifetimesClient::kName, lifetimesObject);
    definition.require(SystemRuntimeClient::kName, systemObject, core::PluginDefinition::Need::Optional);
    definition.require(input::DevicesClient::kName, devicesObject, core::PluginDefinition::Need::Optional);
    definition.require(ui::Ui::kService, uiObject, core::PluginDefinition::Need::Optional);
    definition.hook<&XrPlugin::followRuntimes>(core::Stages::kPlatform);
    definition.hook<&XrPlugin::beginFrames>(core::Stages::kInput, {.before = {"haylen.input"}, .after = {}});
    definition.hook<&XrPlugin::endFrames>(core::Stages::kEndFrame);
}

void XrPlugin::start(core::Engine& engine) {
    xr.start(engine, core::LifetimesClient(lifetimesObject), input::DevicesClient(devicesObject));
    sessionsService.start(xr, engine.getKernel().getLifetimes());
    inlineRuntime = std::make_unique<InlineRuntime>(engine);
    inlineHandle = xr.add(inlineRuntime->getClient(), 0);
    if (engine.getDevelopmentSession() != nullptr && engine.getConfig().debug.xrSimulator) {
        simulatorRuntime = std::make_unique<SimulatorRuntime>(engine);
        simulatorHandle = xr.add(simulatorRuntime->getClient(), 0);
    }

    const SystemRuntimeClient system(systemObject);
    if (system.isPresent()) {
        systemHandle = xr.add(system.getRuntime(), 0);
    }

    engine.getGraphics().follow({.released = [this](gpu::Device&) { xr.loseDevice(); }}, getLifetime());

    // The button that enters XR joins the UI of an app that keeps the UI.
    if (ui::Ui* ui = engine.findService<ui::Ui>()) {
        button = ui->getComponents().add<SessionButton>(std::string(SessionButton::kKind), [this] { return std::make_unique<SessionButton>(xr); }, getLifetime());
    }
}

void XrPlugin::stop(core::Engine&) {
    if (systemHandle != 0) {
        xr.remove(std::exchange(systemHandle, 0));
    }

    if (simulatorHandle != 0) {
        xr.remove(std::exchange(simulatorHandle, 0));
    }

    xr.remove(std::exchange(inlineHandle, 0));
    sessionsService.stop();
    xr.stop();
    simulatorRuntime.reset();
    inlineRuntime.reset();
}

// A session moves by itself, so the engine plays every frame while one is open, also in an app that redraws only on change.
void XrPlugin::followRuntimes(core::Engine& engine, const core::Plugin::StageContext& context) {
    inlineRuntime->update(context.delta);
    if (simulatorRuntime != nullptr) {
        simulatorRuntime->update(context.delta);
    }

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
