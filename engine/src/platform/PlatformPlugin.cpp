#include "haylen/platform/PlatformPlugin.hpp"

#include <algorithm>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/graphics/ExternalTextures.hpp"
#include "haylen/graphics/RenderTargetsClient.hpp"
#include "haylen/platform/AppOutputsClient.hpp"
#include "haylen/platform/BridgeClient.hpp"
#include "haylen/platform/Screens.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/platform/WindowRequestsClient.hpp"
#include "haylen/storage/SettingsSectionsClient.hpp"
#include "platform/AccessibilityRelay.hpp"
#include "platform/AppOutputsService.hpp"
#include "platform/BridgeRelay.hpp"
#include "platform/BridgeService.hpp"
#include "platform/WindowRequestsService.hpp"

namespace haylen::platform {

PlatformPlugin::PlatformPlugin(AccessibilityRelay& accessibility, BridgeRelay& bridge, NativeLibraries& libraries, PluginStreams& streams) : accessibilityRelay(accessibility), bridgeRelay(bridge), nativeLibraries(libraries), pluginStreams(streams), windowRequests(std::make_unique<WindowRequestsService>()), bridgeService(std::make_unique<BridgeService>()), appOutputs(std::make_unique<AppOutputsService>()) {}

PlatformPlugin::~PlatformPlugin() = default;

void PlatformPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.platform");
    definition.setName("Platform");
    definition.provide(*this);
    definition.provide(BridgeClient::kName, bridgeService->getObject());
    definition.provide(WindowRequestsClient::kName, windowRequests->getObject());
    definition.provide(AppOutputsClient::kName, appOutputs->getObject());
    definition.require(graphics::ExternalTextures::kService, externalTexturesObject);
    definition.require(graphics::RenderTargetsClient::kName, renderTargetsObject);
    definition.require(storage::SettingsSectionsClient::kName, sectionsObject, core::PluginDefinition::Need::Optional);
}

void PlatformPlugin::start(core::Engine& engine) {
    bridgeRelay.attach(engine.getPlatform());
    accessibilityRelay.attach(engine.getAccessibility());
    bridgeService->start(engine.getPlatform(), engine.getScreens(), engine.getKernel().getLifetimes());
    windowRequests->start(engine.getWindow(), engine.getKernel().getLifetimes());
    appOutputs->start(engine, graphics::RenderTargetsClient(renderTargetsObject));

    const storage::SettingsSectionsClient sections(sectionsObject);
    if (sections.isPresent()) {
        platform::Window& window = engine.getWindow();
        settings.emplace("window", [&window](core::Json stored) { return captureWindow(window, std::move(stored)); }, [&window](const core::Json& stored) { applyWindow(window, stored); });
        settings->add(sections);
    }
}

core::Json PlatformPlugin::captureWindow(const platform::Window& window, core::Json stored) {
    stored["fullscreen"] = window.isFullscreen();
    return stored;
}

// A platform that keeps the window as it is, such as a browser that wants a gesture of the person first, leaves it as it is and says why.
void PlatformPlugin::applyWindow(platform::Window& window, const core::Json& stored) {
    const core::Json fullscreen = storage::JsonSettingsSection::readField(stored, "window", "fullscreen", core::Json::value_t::boolean);
    if (fullscreen.is_null()) {
        return;
    }

    // clang-format off
    window.setFullscreen(fullscreen.get<bool>(), [](const platform::SystemAnswer& answer) {
        if (answer.state != platform::SystemAnswer::State::Granted) {
            core::Log::warning("The window stays as it is instead of the \"window.fullscreen\" of the preferences. {}", answer.message);
        }
    });
    // clang-format on
}

// The streams outlive the engine, so their textures let go of the GPU objects and the listeners of this engine, and keep the newest frame for the next one.
void PlatformPlugin::stop(core::Engine& engine) {
    appOutputs->stop();
    windowRequests->stop();
    bridgeService->stop();
    accessibilityRelay.detach(engine.getAccessibility());
    bridgeRelay.detach(engine.getPlatform());
    if (settings) {
        settings->remove();
        settings.reset();
    }

    for (const Watched& entry : watched) {
        entry.stream->getExternalTexture()->detach();
    }

    watched.clear();
}

void PlatformPlugin::watch(core::Engine& engine, const std::shared_ptr<platform::VideoStream>& stream) {
    if (std::ranges::find(watched, stream, &Watched::stream) != watched.end()) {
        return;
    }

    core::Connection entry = engine.getService<graphics::ExternalTextures>().add(stream->getExternalTexture(), getLifetime());
    watched.push_back({.stream = stream, .entry = core::ScopedConnection(std::move(entry))});
}

} // namespace haylen::platform
