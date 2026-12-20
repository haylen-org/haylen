#include "haylen/plugins/PlatformPlugin.hpp"

#include <algorithm>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/graphics/ExternalTextures.hpp"
#include "platform/AccessibilityRelay.hpp"
#include "platform/BridgeRelay.hpp"

namespace haylen::plugins {

void PlatformPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.platform");
    definition.setName("Platform");
    definition.provide(*this);
}

void PlatformPlugin::start(core::Engine& engine) {
    platform::BridgeRelay::attach(engine.getPlatform());
    platform::AccessibilityRelay::attach(engine.getAccessibility());
}

// The streams outlive the engine, so their textures let go of the GPU objects and the listeners of this engine, and keep the newest frame for the next one.
void PlatformPlugin::stop(core::Engine& engine) {
    platform::AccessibilityRelay::detach(engine.getAccessibility());
    platform::BridgeRelay::detach(engine.getPlatform());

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

} // namespace haylen::plugins
