#include "haylen/plugins/PlatformPlugin.hpp"

#include <algorithm>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/Stages.hpp"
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
