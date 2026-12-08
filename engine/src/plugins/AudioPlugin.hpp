#pragma once

#include "haylen/audio/Mixer.hpp"
#include "haylen/core/ConnectionScope.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/ScopedConnection.hpp"

namespace haylen::plugins {

// Registers the `sound` asset type, which decodes `.wav`, `.ogg`, `.mp3` and `.flac` files and streams them instead when the `stream` option is set. It applies the engine pause to the mixer and handles audio interruptions from the audio device and from the platform, whose events of the bus it hears before the app does: an interruption pauses the mixer and publishes `audioInterrupted`, its end resumes the mixer and publishes `audioResumed` once the app is active, a route change publishes `audioRouteChanged`, and an output that the platform unlocks publishes `audioUnlocked`. An output that the system refused tries to open again whenever the app becomes active.
class AudioPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.audio.AudioPlugin";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;
    void update(core::Engine& engine, const core::Plugin::StageContext& context);

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

  private:
    // Whether the state of the output changed since the last update, which the next update publishes.
    [[nodiscard]] bool isMoving() const;

    void handleDeviceEvent(core::Engine& engine, audio::Mixer::DeviceEvent deviceEvent);
    void beginInterruption(core::Engine& engine);
    void endInterruption(core::Engine& engine);

    core::ConnectionScope listeners;
    core::ScopedConnection deviceConnection;
    audio::Mixer::OutputState outputState = audio::Mixer::OutputState::Unavailable;
    const audio::Mixer* mixer = nullptr;
};

} // namespace haylen::plugins
