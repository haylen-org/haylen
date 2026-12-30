#pragma once

#include <memory>
#include <optional>
#include <string_view>

#include "haylen/assets/Manager.hpp"
#include "haylen/audio/Audio.hpp"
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

namespace haylen::audio {

// Provides `Audio`, the built-in audio of the app: it owns the mixer of the app and its output, which `getMixer` returns, the decoders of sound files, the sounds and the effects of the engine and the audio session of the app, which it provides as the services `haylen.audio.Mixer`, `haylen.audio.Decoders`, `haylen.audio.Sounds`, `haylen.audio.Effects` and `haylen.audio.Session` of the plugin contract for plugins of any language, and registers the `sound` asset type, which decodes the files of every format that they read, `.wav`, `.ogg`, `.mp3` and `.flac` from the start, and streams them instead when the `stream` option is set. The mixer opens the output that the platform gives the app with the latency of `haylen.json` once the audio session of the system took the session that holds no request, and a limiter on the `master` bus unless `haylen.json` leaves it out. The plugin applies the engine pause to the mixer and follows the app state: the output stops in the background, unless the app plays there while a voice plays, and goes silent while native UI covers the app or, with `muteOnFocusLoss`, while the app is not active. It handles audio interruptions from the audio device and from the platform, whose audio focus it hears before the app does: an interruption pauses the mixer and publishes `audioInterrupted`, its end resumes the mixer and publishes `audioResumed` once the app is active, a route change publishes `audioRouteChanged`, an output that the platform unlocks publishes `audioUnlocked`, and a voice of a streamed sound that began or ended waiting for the bytes of its file publishes `audioBuffering`. An output that the system refused tries to open again whenever the app becomes active. An output that rests, since the app played nothing for some seconds, starts again with the first press of the person. The volume and the mute of every bus are the section `audio` of the settings of the storage, as the groups `audio.volume` and `audio.muted` whose keys are the bus names, and a bus that the app adds after the settings applied takes its stored values as it comes.
class DecodersService;
class EffectsService;
class MixerService;
class SessionService;
class SoundsService;

class AudioPlugin final : public core::Plugin, public Audio {
  public:
    // Takes the output that the platform gives the app, the audio device of the system or a mixer that only keeps time, which the audio output `haylen.audio.Output` of a runtime or a plugin replaces when one provides it.
    explicit AudioPlugin(Mixer::Setup platformSetup);
    ~AudioPlugin() override;

    AudioPlugin(const AudioPlugin&) = delete;
    AudioPlugin& operator=(const AudioPlugin&) = delete;

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;
    void update(core::Engine& engine, const core::Plugin::StageContext& context);

    // Advances the mixer, follows the app state and asks an app that redraws on change for the next frame while the output changes, in the stage `haylen.stage.platform`, which runs in every frame.
    void advance(core::Engine& engine, const core::Plugin::StageContext& context);

    // Turns the sound that plays in the background off and on within what the app declared to the system, through `Engine::setBackgroundAudio`, and the output of an app in the background follows at once: it stops when the sound may no longer play there, and plays again in the next frame when a voice plays.
    void setBackground(core::Engine& engine, bool value) override;

  private:
    // The groups of the section `audio` of the settings.
    static constexpr const char* kVolumes = "volume";
    static constexpr const char* kMuted = "muted";

    // Bus names may hold dots, so every bus is a key of one group instead of a part of a dotted path, and a bus that the app has not created keeps what the group stored for it.
    [[nodiscard]] static core::Json captureBuses(const Mixer& source, core::Json stored);

    // Sets the buses that exist, once every stored value has its type, and `applyBus` sets each other one when the app adds it.
    static void applyBuses(Mixer& target, const core::Json& stored);
    static void applyBus(Mixer& target, Mixer::BusId bus, const core::Json& stored);

    // Returns a group of the section, an empty one when the section lacks it. Throws `std::invalid_argument` naming the preference for a value of another type than the group takes.
    [[nodiscard]] static core::Json readGroup(const core::Json& stored, std::string_view group, core::Json::value_t type);

    [[nodiscard]] Sound readSound(assets::Manager::Request& request) const;

    void handleDeviceEvent(core::Engine& engine, Mixer::DeviceEvent deviceEvent);
    void beginInterruption(core::Engine& engine);
    void endInterruption(core::Engine& engine);
    void enterBackground(const core::Engine& engine);
    void leaveBackground();
    void followBackground(const core::Engine& engine);
    void applyMute(const core::Engine& engine);
    void followHeadphones();

    Mixer::Setup setup;
    Decoders decoders;
    std::unique_ptr<MixerService> mixerService;
    std::unique_ptr<DecodersService> decodersService;
    std::unique_ptr<EffectsService> effectsService;
    std::unique_ptr<SoundsService> soundsService;
    std::unique_ptr<SessionService> sessionService;
    core::ConnectionScope listeners;
    core::ScopedConnection deviceConnection;
    core::ScopedConnection bufferingConnection;
    core::ScopedConnection failureConnection;
    Mixer::OutputState outputState = Mixer::OutputState::Unavailable;
    HaylenObject inputObject{};
    HaylenObject sectionsObject{};
    HaylenObject outputObject{};
    HaylenObject systemSessionObject{};
    core::ScopedConnection busConnection;
    std::optional<storage::JsonSettingsSection> settings;

    // The section `audio` as the preferences last gave or took it, for the buses that the app adds later.
    core::Json storedBuses = core::Json::object();

    // Whether the app is in the background, and whether its output plays there, which it does while the app plays in the background and a voice plays.
    bool background = false;
    bool backgroundPlaying = false;

    // Whether the app has the audio focus of the platform, which always tells when the app has it again, so an app that becomes active without it stays without the sound.
    bool focused = true;
};

} // namespace haylen::audio
