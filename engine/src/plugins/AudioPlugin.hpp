#pragma once

#include <optional>

#include "haylen/assets/Manager.hpp"
#include "haylen/audio/Decoders.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ConnectionScope.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/storage/JsonSettingsSection.hpp"

namespace haylen::plugins {

// Provides the decoders of sound files as the service `haylen.audio.Decoders` and registers the `sound` asset type, which decodes the files of every format that they read, `.wav`, `.ogg`, `.mp3` and `.flac` from the start, and streams them instead when the `stream` option is set. It applies the engine pause to the mixer and handles audio interruptions from the audio device and from the platform, whose events of the bus it hears before the app does: an interruption pauses the mixer and publishes `audioInterrupted`, its end resumes the mixer and publishes `audioResumed` once the app is active, a route change publishes `audioRouteChanged`, and an output that the platform unlocks publishes `audioUnlocked`. An output that the system refused tries to open again whenever the app becomes active. The volume and the mute of every bus are the section `audio` of the settings of the storage, as the groups `audio.volume` and `audio.muted` whose keys are the bus names.
class AudioPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.audio.Audio";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;
    void update(core::Engine& engine, const core::Plugin::StageContext& context);

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

  private:
    // Whether the state of the output changed since the last update, which the next update publishes.
    [[nodiscard]] bool isMoving() const;

    // Bus names may hold dots, so every bus is a key of one group instead of a part of a dotted path, and a bus that the app has not created keeps what the group stored for it.
    [[nodiscard]] static core::Json captureBuses(const audio::Mixer& source, core::Json stored);
    static void applyBuses(audio::Mixer& target, const core::Json& stored);

    [[nodiscard]] audio::Sound readSound(assets::Manager::Request& request) const;

    void handleDeviceEvent(core::Engine& engine, audio::Mixer::DeviceEvent deviceEvent);
    void beginInterruption(core::Engine& engine);
    void endInterruption(core::Engine& engine);

    audio::Decoders decoders;
    core::ConnectionScope listeners;
    core::ScopedConnection deviceConnection;
    audio::Mixer::OutputState outputState = audio::Mixer::OutputState::Unavailable;
    const audio::Mixer* mixer = nullptr;
    HaylenObject sectionsObject{};
    std::optional<storage::JsonSettingsSection> settings;
};

} // namespace haylen::plugins
