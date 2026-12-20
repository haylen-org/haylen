#include "haylen/plugins/PlatformPlugin.hpp"

#include <algorithm>
#include <tuple>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/storage/SettingsStore.hpp"
#include "platform/AccessibilityRelay.hpp"
#include "platform/BridgeRelay.hpp"

namespace haylen::plugins {

void PlatformPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.platform");
    definition.setName("Platform");
    definition.provide(*this);
    definition.hook<&PlatformPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&PlatformPlugin::beginFrame>(core::Stages::kPreUpdate);
}

void PlatformPlugin::start(core::Engine& engine) {
    platform::BridgeRelay::attach(engine.getPlatform());
    platform::AccessibilityRelay::attach(engine.getAccessibility());

    if (storage::SettingsStore* settings = engine.findService<storage::SettingsStore>()) {
        platform::Window& window = engine.getWindow();
        storage::SettingsStore::Section section{.capture = [&window](core::Json stored) { return captureWindow(window, std::move(stored)); }, .apply = [&window](const core::Json& stored) { applyWindow(window, stored); }};
        std::ignore = settings->add("window", std::move(section), getLifetime());
    }
}

core::Json PlatformPlugin::captureWindow(const platform::Window& window, core::Json stored) {
    stored["fullscreen"] = window.isFullscreen();
    return stored;
}

// A platform that keeps the window as it is, such as a browser that wants a gesture of the person first, leaves it as it is and says why.
void PlatformPlugin::applyWindow(platform::Window& window, const core::Json& stored) {
    const core::Json fullscreen = storage::SettingsStore::readField(stored, "window", "fullscreen", core::Json::value_t::boolean);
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

void PlatformPlugin::stop(core::Engine& engine) {
    platform::AccessibilityRelay::detach(engine.getAccessibility());
    platform::BridgeRelay::detach(engine.getPlatform());

    for (const std::shared_ptr<platform::VideoStream>& stream : videoStreams) {
        stream->detach();
    }

    videoStreams.clear();
    updating.clear();
}

void PlatformPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (isMoving()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

bool PlatformPlugin::isMoving() const {
    return std::ranges::any_of(videoStreams, [](const std::shared_ptr<platform::VideoStream>& stream) { return stream->hasNewFrame(); });
}

// The listeners of a frame may start watching more streams, which wait for the next frame.
void PlatformPlugin::beginFrame(core::Engine& engine, const core::Plugin::StageContext&) {
    updating.assign(videoStreams.begin(), videoStreams.end());
    for (const std::shared_ptr<platform::VideoStream>& stream : updating) {
        stream->update(engine.getGraphics());
    }

    updating.clear();
}

void PlatformPlugin::watch(std::shared_ptr<platform::VideoStream> stream) {
    if (std::ranges::find(videoStreams, stream) == videoStreams.end()) {
        videoStreams.push_back(std::move(stream));
    }
}

} // namespace haylen::plugins
