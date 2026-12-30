#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/audio/ChannelLayout.hpp"
#include "haylen/audio/Effect.hpp"
#include "haylen/audio/Emitter.hpp"
#include "haylen/audio/HrtfSet.hpp"
#include "haylen/audio/Listener.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/audio/OutputClient.hpp"
#include "haylen/audio/OutputSettings.hpp"
#include "haylen/audio/Session.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/audio/Spatialization.hpp"
#include "haylen/audio/Spatializer.hpp"
#include "haylen/audio/Tap.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/platform/AudioRouteClient.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::platform {
class AudioStream;
}

namespace haylen::audio {

struct MixerState;

// Mixes sounds through buses. The `master` bus feeds the output, and `music`, `sfx`, `ui` and `ambience` exist from the start. Every call runs on the frame thread, and calls with a voice that already finished do nothing. Volumes, pans, positions and spatialization settings must be finite, pitches finite and above 0 and fades from 0 to `kMaxFadeSeconds`, or the call throws `std::invalid_argument`.
class Mixer final {
  public:
    // The events of the audio output, which the audio plugin publishes and registers when it starts: an interruption of the system began or ended, the route of the output changed, and a browser let the output play after the first gesture of the person.
    struct AudioInterrupted {
        static void describe(core::TypeBuilder<AudioInterrupted>& type) {
            type.name("AudioInterrupted").category(core::TypeDescriptor::Category::Event);
        }
    };
    struct AudioResumed {
        static void describe(core::TypeBuilder<AudioResumed>& type) {
            type.name("AudioResumed").category(core::TypeDescriptor::Category::Event);
        }
    };
    struct AudioRouteChanged {
        static void describe(core::TypeBuilder<AudioRouteChanged>& type) {
            type.name("AudioRouteChanged").category(core::TypeDescriptor::Category::Event);
        }
    };
    struct AudioUnlocked {
        static void describe(core::TypeBuilder<AudioUnlocked>& type) {
            type.name("AudioUnlocked").category(core::TypeDescriptor::Category::Event);
        }
    };

    using VoiceId = std::uint64_t;

    // A voice of a streamed sound began or ended playing silence because the bytes of its file have not arrived, such as those of a file of the network. The audio plugin publishes it, and a voice that ends while it buffers ends its buffering.
    struct AudioBuffering {
        VoiceId voice = 0;
        bool buffering = false;

        static void describe(core::TypeBuilder<AudioBuffering>& type) {
            type.name("AudioBuffering").category(core::TypeDescriptor::Category::Event).field<&AudioBuffering::voice>("voice").field<&AudioBuffering::buffering>("buffering");
        }
    };

    // A voice of a streamed sound ended early because its file could not be read to its end, such as one whose server went away. The audio plugin publishes it.
    struct AudioPlaybackFailed {
        VoiceId voice = 0;
        std::string message;

        static void describe(core::TypeBuilder<AudioPlaybackFailed>& type) {
            type.name("AudioPlaybackFailed").category(core::TypeDescriptor::Category::Event).field<&AudioPlaybackFailed::voice>("voice").field<&AudioPlaybackFailed::message>("message");
        }
    };

    // A bus of the mixer, which `addBus` and `findBus` return and which callers keep, so no call finds a bus by its name. The names of buses belong to scripts and files, and no other bus takes the id of one that was removed.
    struct BusId {
        std::uint32_t value = 0;

        friend bool operator==(BusId, BusId) = default;
    };

    // How a bus joins the mixer: the bus that it plays through, or `kMaster` without one, and the owner that it ends with, or none for a bus that stays until it is removed.
    struct BusOptions {
        std::optional<BusId> parent{};
        core::Lifetime owner{};
    };

    // The buses that every mixer starts with.
    static constexpr BusId kMaster{0};
    static constexpr BusId kMusic{1};
    static constexpr BusId kSfx{2};
    static constexpr BusId kUi{3};
    static constexpr BusId kAmbience{4};

    static constexpr float kMaxFadeSeconds = 86400.0F;
    static constexpr std::uint8_t kDefaultPriority = 128;

    // The taps that may be open at once, on every bus together.
    static constexpr std::size_t kMaxTaps = 8;

    // Every stop, pause and steal fades over this long at least, so a waveform cut far from zero never clicks.
    static constexpr float kDeclickSeconds = 0.005F;

    // The share of the volume of the master bus that the mixer keeps while it ducks under the player of a request of the audio session, and the seconds of the fade to it and back.
    static constexpr float kDuckVolume = 0.25F;

    // The share of its sound that the ear away from a voice right at its side hears where the output may be headphones, 9 decibels under the near ear, which is about what the head takes from the sound of the other side.
    static constexpr float kFarEarGain = 0.35F;
    static constexpr float kDuckSeconds = 0.25F;

    // Why every voice pauses at once. Each reason holds voices on its own, so ending one pause never resumes a voice that another reason or the app still holds.
    enum class PauseReason : std::uint8_t {
        App,
        Interruption,
    };

    // What the output does: it plays while it runs, it waits for the user to interact with the page while it is locked, which browsers do before the first tap, click or key, it holds its sound while the app is in the background or an interruption holds it, and it is unavailable without a device, while the device opens and when the system refuses it.
    using OutputState = MixerClient::OutputState;

    // What the audio device or the platform reports. Calls, alarms and Siri interrupt the audio on iOS, the audio focus does on Android, and the route changes when the output moves, such as when headphones are unplugged.
    enum class DeviceEvent : std::uint8_t {
        InterruptionBegan,
        InterruptionEnded,
        RouteChanged,
    };

    // How a positional voice sounds from its place. `Speakers` pans it to the speakers of the layout, `Hrtf` plays it through the responses of the ears of a head, so on headphones it sounds from around, above and below the listener, `Auto` takes `Hrtf` while headphones play the mix and `Speakers` otherwise, and `Inherit` takes the model of its bus, where `master` resolves it to `Auto`. A layout other than stereo always pans to its speakers.
    using PanningModel = MixerClient::PanningModel;

    // Whether headphones play the mix, in the words of the route of the platform, which reports it, and `Unknown` where it reports nothing.
    using Headphones = platform::AudioRouteClient::Headphones;

    // A mixer with a device plays in real time through the audio device of the platform. A mixer without one mixes only when `render` asks, or, when it keeps time, mixes the time of each update into silence, as a device that nobody hears would play it. Hosts give the device the audio output of their platform, `haylen.audio.Output`, where the audio library of the engine knows none of the system, such as the output of the page in browsers or the output of a port. The mix plays in the layout, which the output converts to the speakers it has, such as 5.1 mixed down to the two channels of headphones, and without a layout the mix follows the layout that the output reports each time it opens, in stereo until then and for a mixer without a device. Hosts give the device the route of their system output, `haylen.platform.AudioRoute`, and where its audio session opens fewer channels than the route has unless the app asks for them, such as on iOS, the device asks for the channels of the layout, or for every channel of the route without one, and opens again once a change of the route leaves it with other speakers. The most binaural voices bound how many positional voices play through the responses of the ears at once, the loudest first, while the others that ask for them play as a balance of the ears. The voice plays the output as the speech of a call, which the voice mode of the audio session asks for.
    struct Setup {
        bool device = true;
        bool keepsTime = false;
        std::uint32_t sampleRate = 48000;
        std::optional<ChannelLayout::Kind> layout = ChannelLayout::Kind::Stereo;
        std::size_t maxVoices = 128;
        std::size_t maxBinauralVoices = 16;
        bool voice = false;
        OutputSettings::Latency latency = OutputSettings::Latency::Balanced;
        audio::OutputClient output{};
        platform::AudioRouteClient route{};
    };

    // A looping voice repeats the part of its sound between the loop start and the loop end in seconds, the whole sound by default, after it played from its start to the loop end once. An emitter makes the voice positional. A pitch variation picks the pitch of each play at random within pitch plus or minus the variation, so repeated sounds never sound exactly alike. The process mode decides whether the voice plays while the engine is paused, where `Inherit` takes the mode of its bus, and the effects process the voice in order before its bus. When every voice plays, a new one stops the voice of the lowest priority, the quietest among them and then the oldest. The low-frequency send from 0 to 1 plays that share of the voice through the low-frequency channel of a layout that has one, and the panning model decides how a positional voice sounds from its place.
    struct PlayOptions {
        BusId bus = kSfx;
        float volume = 1.0F;
        float pitch = 1.0F;
        float pitchVariation = 0.0F;
        float pan = 0.0F;
        float lowFrequencySend = 0.0F;
        bool loop = false;
        float fadeIn = 0.0F;
        float startAt = 0.0F;
        std::optional<Emitter> emitter{};
        core::ProcessMode processMode = core::ProcessMode::Inherit;
        std::vector<std::shared_ptr<Effect>> effects{};
        std::uint8_t priority = kDefaultPriority;
        float loopStart = 0.0F;
        std::optional<float> loopEnd{};
        PanningModel panningModel = PanningModel::Inherit;
    };

    // The voices that one sound may play at once and the seconds of app time between two plays of it. A play beyond the voices stops the oldest or the quietest voice of the sound, or starts nothing with `Steal::None`, and a play within the cooldown starts nothing, returning the id of a voice that already finished.
    struct Limit {
        using Steal = MixerClient::Steal;

        std::size_t voices = 0;
        float cooldown = 0.0F;
        Steal steal = Steal::Oldest;
    };

    // What lies between a positional voice and the listener, such as a wall or a door, each share from 0 to 1. The direct share lowers the voice and muffles its highs more, so 1 silences what the listener hears straight from it, and the reverb share lowers its sends, such as those of the zones it plays in.
    struct Occlusion {
        float direct = 0.0F;
        float reverb = 0.0F;
    };

    // An area of one space that changes the positional voices inside it, such as a cave or a hall: it routes them to its bus, sends them to its reverb bus at its send level, or both. A box spans its half extents around its center, turned by its rotation, and a sphere its radius. The send grows from nothing at the edge to its level at the blend distance inside, and where zones overlap the zone of the highest priority wins, the one added last among equals.
    struct Zone {
        using Shape = MixerClient::ZoneShape;

        Emitter::Space space = Emitter::Space::World;
        Shape shape = Shape::Box;
        math::Vec3 center{};
        math::Vec3 halfExtents{1.0F, 1.0F, 1.0F};
        float radius = 1.0F;
        math::Quat rotation = math::Quat::identity();
        float blend = 0.0F;
        std::optional<BusId> bus{};
        std::optional<BusId> reverbBus{};
        float send = 1.0F;
        std::int32_t priority = 0;

        // Returns how far inside the area the point lies, its distance to the nearest edge, which is below 0 outside the area.
        [[nodiscard]] float getDepth(math::Vec3 point) const noexcept;
    };

    using ZoneId = std::uint64_t;

    // A looping track plays from its start to the loop end and repeats from the loop start, so one file holds an intro and a loop without a gap.
    struct MusicOptions {
        BusId bus = kMusic;
        float volume = 1.0F;
        float fade = 1.0F;
        bool loop = true;
        float startAt = 0.0F;
        float loopStart = 0.0F;
        std::optional<float> loopEnd{};
    };

    // What a bus plays right now, for debug statistics. The counts cover the voices that play through the bus itself, and `processing` tells whether its process mode runs in the current pause state.
    struct BusStats {
        BusId bus;
        std::string name;
        std::size_t voices = 0;
        std::size_t playing = 0;
        std::size_t paused = 0;
        bool processing = true;
    };

    // Throws `std::invalid_argument` for a setup without a sample rate, channels or voices, or that mixes with other apps outside the playback session, and `std::runtime_error` when the audio engine cannot start. The device opens on a thread of its own and plays from the first update after it opened. A device that the system refuses, or that does not answer for a few seconds, leaves the output unavailable, and the log writes one warning. The voices of streamed sounds decode on the I/O pool of the job system, which must outlive the mixer.
    Mixer(const Setup& setup, core::JobSystem& jobs);
    ~Mixer();

    Mixer(const Mixer&) = delete;
    Mixer& operator=(const Mixer&) = delete;

    // Starts a voice. When every voice is busy, the voice that is not music with the lowest priority stops to make room, the quietest of them and then the oldest, and the limit of the sound may steal one of its own voices or start nothing. Throws `std::invalid_argument` for an empty sound, a bus that the mixer does not have, a pitch variation below 0 or not below the pitch, a fade-in or start time that is not finite, and a start time or a loop region for a live sound, whose source plays only forward, and a call that throws stops no voice.
    VoiceId play(const Sound& sound, const PlayOptions& options = kDefaultPlayOptions);

    // Starts a voice that plays the audio stream as its samples arrive, resampled to the mixer, and silent where they have not arrived. Once it started, it takes the stream over from the voice that played it before, so a call that throws leaves the stream with that voice, and it never ends by itself. A pitch other than 1 reads the stream faster or slower, which suits a producer that keeps ahead of the voice, such as the sound of a video. Throws `std::invalid_argument` for an empty stream and for options with a loop, a start time or a pitch variation, which a live stream cannot take.
    VoiceId play(const std::shared_ptr<platform::AudioStream>& stream, const PlayOptions& options = kDefaultPlayOptions);
    void stop(VoiceId voice, float fadeOutSeconds = 0.0F);

    // Limits the voices and the plays of a sound, which a limit of no voices and no cooldown removes. Throws `std::invalid_argument` for an empty sound or a cooldown that is negative or not finite.
    void setLimit(const Sound& sound, const Limit& limit);
    [[nodiscard]] std::optional<Limit> getLimit(const Sound& sound) const;

    // Pauses or resumes a voice for the app. A voice that the app paused stays paused when the engine pause or a pause of every voice ends.
    void setPaused(VoiceId voice, bool paused);
    [[nodiscard]] bool isPaused(VoiceId voice) const;
    void setVolume(VoiceId voice, float volume);
    [[nodiscard]] float getVolume(VoiceId voice) const;
    void setPitch(VoiceId voice, float pitch);
    [[nodiscard]] float getPitch(VoiceId voice) const;

    // Seeds the generator behind pitch variation, which makes it repeatable.
    void seedVariation(std::uint64_t seed) noexcept;
    void setPan(VoiceId voice, float pan);
    [[nodiscard]] float getPan(VoiceId voice) const;

    // Sets the share of the voice from 0 to 1 that the low-frequency channel plays. Throws `std::invalid_argument` for a share outside 0 to 1.
    void setLowFrequencySend(VoiceId voice, float send);
    [[nodiscard]] float getLowFrequencySend(VoiceId voice) const;

    // Moves the emitter of a voice to a place on the plane of a 2D scene or in the world of a 3D scene, keeping its velocity, direction and cone, and makes the voice positional.
    void setPosition(VoiceId voice, math::Vec2 position);
    void setPosition(VoiceId voice, math::Vec3 position);

    // Gives a voice its emitter, which makes it positional. Throws `std::invalid_argument` for a position, velocity or direction that is not finite, a direction of no length, a cone whose angles do not run 0 <= inner <= outer <= a full turn or whose outer gains lie outside 0 to 1, or a falloff that `setSpatialization` would refuse.
    void setEmitter(VoiceId voice, const Emitter& value);
    [[nodiscard]] std::optional<Emitter> getEmitter(VoiceId voice) const;

    // Fills the list with the emitter of every positional voice, the paused voices among them, in the storage it holds.
    void readEmitters(std::vector<Emitter>& emitters) const;

    // Sets what lies between a positional voice and the listener, which a helper that casts rays in a world sets in every step. Throws `std::invalid_argument` for a voice that is not positional or a share outside 0 to 1.
    void setOcclusion(VoiceId voice, const Occlusion& value);
    [[nodiscard]] Occlusion getOcclusion(VoiceId voice) const noexcept;

    // Sends a share of a voice after its effects to another bus too, such as a bus with a reverb, where a level of 0 takes the send away. Throws `std::invalid_argument` for a bus that the mixer does not have, the bus that the voice plays on or a level outside 0 to 1.
    void setSend(VoiceId voice, BusId bus, float level);
    [[nodiscard]] float getSend(VoiceId voice, BusId bus) const;

    // Moves a voice to another bus while it plays, with its effects and sends. A zone that routes the voice keeps it on the bus of the zone while it plays inside, and the voice comes back to this bus when it leaves. Throws `std::invalid_argument` for a bus that the mixer does not have.
    void setVoiceBus(VoiceId voice, BusId bus);

    // Returns the bus that a voice plays on, which a zone may route it to, or nothing for a voice that ended.
    [[nodiscard]] std::optional<BusId> getVoiceBus(VoiceId voice) const noexcept;

    // Adds a zone, which changes the positional voices of its space from the next update. Throws `std::invalid_argument` for a center, rotation, size or blend that is not finite, a box or sphere without size, a negative blend, a send outside 0 to 1, a bus that the mixer does not have or a zone that changes nothing.
    ZoneId addZone(const Zone& zone);
    void setZone(ZoneId id, const Zone& zone);

    // Removes a zone, whose voices go back to their own bus and sends. Removing a zone that is gone does nothing.
    void removeZone(ZoneId id);
    [[nodiscard]] std::optional<Zone> getZone(ZoneId id) const;

    // Sets how a positional voice sounds from its place, which it follows at once.
    void setPanningModel(VoiceId voice, PanningModel model);
    [[nodiscard]] PanningModel getPanningModel(VoiceId voice) const;

    // Returns what the spatializer gave a positional voice when it last placed it, or nothing for a voice that is not positional.
    [[nodiscard]] std::optional<Spatializer::Mix> getSpatialMix(VoiceId voice) const;
    [[nodiscard]] core::ProcessMode getProcessMode(VoiceId voice) const;

    // Returns `true` while the voice plays or is paused. A voice that was stopped is over at once, even while it fades out.
    [[nodiscard]] bool isActive(VoiceId voice) const;
    [[nodiscard]] double getTime(VoiceId voice) const;

    // Moves the playback of a voice to a time in seconds, kept between 0 and the length of its sound, such as when a player drags the progress of a track. Throws `std::invalid_argument` for a time that is not finite, for a voice of a live stream, which plays its samples as they arrive, and for a voice of a live sound, whose source plays only forward.
    void setTime(VoiceId voice, float seconds);
    void stopAll(float fadeOutSeconds = 0.0F);
    [[nodiscard]] std::size_t getVoiceCount() const noexcept;

    // Whether any voice plays now, which a voice that is paused, stopped or finished does not.
    [[nodiscard]] bool isPlaying() const noexcept;

    // Holds the plays of sounds, so `play` and `playMusic` start nothing and return the id of a voice that already finished, as a play within the cooldown of its sound does, while the voices that play go on and the voices of streams start. The audio plugin holds them while the snapshots play steps again after a restore, so a sound of a step never plays twice.
    void setHoldingPlays(bool value) noexcept;
    [[nodiscard]] bool isHoldingPlays() const noexcept;

    // Pauses every voice that exists now for the reason, and resumes the voices that the reason holds. Voices started later play.
    void pauseAll(PauseReason reason = PauseReason::App);
    void resumeAll(PauseReason reason = PauseReason::App);

    // Adds an effect at the end of the chain of a voice or a bus. Throws `std::invalid_argument` for an effect that already processes another bus or voice, or that another mixer used.
    void addEffect(VoiceId voice, std::shared_ptr<Effect> effect);
    void removeEffect(VoiceId voice, const Effect& effect);
    [[nodiscard]] std::vector<std::shared_ptr<Effect>> getEffects(VoiceId voice) const;
    void addBusEffect(BusId bus, std::shared_ptr<Effect> effect);
    void removeBusEffect(BusId bus, const Effect& effect);
    [[nodiscard]] std::vector<std::shared_ptr<Effect>> getBusEffects(BusId bus) const;

    // Plays one music track at a time from its start time, crossfading from the previous track over the fade time, and returns the voice of the track, which pauses, stops, moves its time and takes volume and effects like any voice. Asking for the track that is already playing keeps its voice, paused or not, and only changes its volume. A track that cannot play throws and leaves the current track playing, and a track that the limit of its sound refuses returns the id of a voice that already ended and leaves it playing too.
    VoiceId playMusic(const Sound& sound, const MusicOptions& options = kDefaultMusicOptions);
    void stopMusic(float fadeOutSeconds = 1.0F);

    // Returns the track that plays or is paused, or an empty sound once its voice stops or finishes.
    [[nodiscard]] Sound getMusic() const;

    // Adds a bus under its parent until its owner ends and returns it. Throws `std::invalid_argument` for an empty name, a name that another bus has or an owner that ended. A bus may take the name of one whose owner is retiring, as during a hot reload, with its volume and its mute. Every call that takes a bus throws `std::invalid_argument` for a bus that the mixer does not have.
    BusId addBus(const std::string& name, const BusOptions& options);
    BusId addBus(const std::string& name);

    // Removes a bus with its effects. Its voices and the buses under it go on in its parent, and the sends and the zones that used it lose it, or all of them go to the bus that took its name. Throws `std::invalid_argument` for the buses that every mixer starts with.
    void removeBus(BusId bus);

    // Returns the bus of a name, or nothing when no bus has it.
    [[nodiscard]] std::optional<BusId> findBus(std::string_view name) const;
    [[nodiscard]] bool hasBus(BusId bus) const noexcept;
    [[nodiscard]] const std::string& getBusName(BusId bus) const;
    void setBusVolume(BusId bus, float volume, float fadeSeconds = 0.0F);
    [[nodiscard]] float getBusVolume(BusId bus) const;
    void setBusMuted(BusId bus, bool muted);
    [[nodiscard]] bool isBusMuted(BusId bus) const;

    // Silences the output after every bus, which the engine does while the app state or a cover asks for it, without touching the mutes of the buses that the app sets.
    void setOutputMuted(bool value);
    [[nodiscard]] bool isOutputMuted() const noexcept;

    // Sets the process mode that the voices of a bus inherit. The mode `Inherit` takes the mode of the parent bus, and `master` resolves it to `Pausable`. The buses `music` and `ui` start as `Always`, `sfx` and `ambience` as `Pausable`.
    void setBusProcessMode(BusId bus, core::ProcessMode mode);
    [[nodiscard]] core::ProcessMode getBusProcessMode(BusId bus) const;

    // Whether the voices of a bus hold the audio session of the app while they play, `Hold` for every bus from the start. A voice holds the session while it plays and its bus and every bus above it hold it.
    using BusSession = MixerClient::BusSession;
    void setBusSession(BusId bus, BusSession value);
    [[nodiscard]] BusSession getBusSession(BusId bus) const;

    // Tells whether a voice that holds the audio session plays now.
    [[nodiscard]] bool isHoldingSession() const noexcept;

    // Yields to the player of a request of the audio session: `Duck` lowers the master bus to `kDuckVolume` over `kDuckSeconds`, and `Pause` holds every voice, also those that start meanwhile, until the yield is `None` again.
    void setYield(Session::Yield value);
    [[nodiscard]] Session::Yield getYield() const noexcept;

    // Plays the output as the speech of a call, which the voice mode of the audio session asks for and which opens the output again when it changes.
    void setVoiceOutput(bool value);
    [[nodiscard]] bool isVoiceOutput() const noexcept;

    // Sets the panning model that the voices of a bus inherit. The model `Inherit`, which every bus starts with, takes the model of the parent bus, and `master` resolves it to `Auto`.
    void setBusPanningModel(BusId bus, PanningModel model);
    [[nodiscard]] PanningModel getBusPanningModel(BusId bus) const;

    // Tells the mixer whether headphones play the mix, which the voices of the model `Auto` follow at once. The audio plugin tells it what the route of the platform reports when it starts, when the app becomes active and whenever the route changes.
    void setHeadphones(Headphones value);
    [[nodiscard]] Headphones getHeadphones() const noexcept;

    // Gives the binaural voices the responses of a head, such as a set that a person measured, which the binaural voices that start from then on play while the voices that play keep theirs, or an empty set for the head that the mixer generates at its sample rate. Throws `std::invalid_argument` for a set of another sample rate than the mixer.
    void setHrtfSet(std::shared_ptr<const HrtfSet> value);

    // Returns the set that the binaural voices play, or an empty set while they play the generated head.
    [[nodiscard]] const std::shared_ptr<const HrtfSet>& getHrtfSet() const noexcept;

    // Returns every bus in the order the mixer made them, the buses it starts with first.
    [[nodiscard]] std::vector<BusId> getBuses() const;

    // Fills `stats` with the statistics of every bus, in the order of `getBuses`, in the storage it holds, so a reader that keeps the vector allocates nothing once it grew.
    void readBusStats(std::vector<BusStats>& stats) const;

    // Applies the pause of the engine to every voice by its process mode. The engine calls it whenever its pause changes.
    void setProcessPaused(bool value);
    [[nodiscard]] bool isProcessPaused() const noexcept;

    // Places the listener, which places every positional voice for it at once, so a listener that an app moves to the predicted pose of the head of XR, as the frame of the session tells it before the app updates, hears with that pose in the same frame. Throws `std::invalid_argument` for a position or a velocity that is not finite, or a forward and an up that are not finite, have no length or run along each other.
    void setListener(const Listener& value);
    [[nodiscard]] const Listener& getListener() const noexcept;

    // Moves the listener and every voice and zone of the space `World` to an origin moved by the offset, so each position is smaller by it and nothing sounds different. A 3D node tree whose listener component places the listener calls it as its origin moves. Throws `std::invalid_argument` for an offset that is not finite.
    void shiftOrigin(const math::DVec3& offset);

    // Sets how the positional voices of the space sound, which they follow at once. Throws `std::invalid_argument` for distances outside 0 <= minimum < maximum, a minimum of 0 with the inverse or exponential model, a negative rolloff, Doppler factor or air absorption, or a pan distance or speed of sound that is not positive.
    void setSpatialization(Emitter::Space space, const Spatialization& value);
    [[nodiscard]] const Spatialization& getSpatialization(Emitter::Space space) const noexcept;

    // Replaces the spatializer that turns the place of every positional voice into its mix, such as with the spatializer of a plugin, and places every voice with it at once. Throws `std::invalid_argument` for an empty spatializer.
    void setSpatializer(std::shared_ptr<Spatializer> value);
    [[nodiscard]] const std::shared_ptr<Spatializer>& getSpatializer() const noexcept;

    // Stops the output while the app is in the background, unless the app plays in the background, and then whenever no voice plays there.
    void suspendOutput();

    // Plays the output again, also one that rests because the app played nothing for some seconds, so a sound that comes soon plays without waiting for the output to start. A voice that starts ends the rest by itself.
    void resumeOutput();

    // Queues an event from any thread for the next update, which emits it through `deviceEventReceived`. The device of the mixer reports its own events, and platform code reports what the device cannot see.
    void reportDeviceEvent(DeviceEvent event);

    // Stops the output and pauses every voice for the interruption, while the time of the mix goes on without sound, so a voice that starts while it lasts plays unheard from its start and ends in its time. Ending it resumes the voices that it paused and opens the device again, which reactivates the iOS audio session and restarts the output unless the app is in the background. When the system refuses the audio, the interruption ends all the same and the output stays unavailable, with one warning in the log. Ending an interruption while the output is unavailable, even without one in progress, tries to open the device again.
    void beginInterruption();
    void endInterruption();
    [[nodiscard]] bool isInterrupted() const noexcept;

    // Opens the audio device again, such as after the system reset its audio services, which leaves every output it had open silent. The voices go on and play from the first frame after the device opened.
    void restartOutput();

    // Takes the layout of the output when the mix follows it and the output opened with another one, which builds the mix again in that layout while the output waits: every voice goes on from its cursor with its effects, the fades of voices and buses land on their end, the tails of finished voices end, and the open taps close. Then it emits the device events that arrived, mixes and discards the seconds since the last update while the output of a mixer with a device is unavailable, releases finished voices, refreshes positional voices, measuring their velocities over those seconds, posts the fills that the voices of streamed sounds need to the I/O pool and emits `bufferingChanged` for each voice that began or ended buffering and `playbackFailed` for each voice whose file could not be read to its end. The engine calls it once per frame.
    void update(float deltaSeconds);

    [[nodiscard]] std::uint32_t getSampleRate() const noexcept;
    [[nodiscard]] std::uint32_t getChannels() const noexcept;

    // The speakers that the mix plays to. A positional voice on a layout of more than two channels plays from the speakers around its direction, and on stereo it pans as a balance.
    [[nodiscard]] const ChannelLayout& getLayout() const noexcept;
    [[nodiscard]] bool hasDevice() const noexcept;

    // Tells whether the mix reaches an audio device. It is `false` for a mixer without a device, while the system opens the device and while it refuses the device, when voices, music and fades go on in real time without sound.
    [[nodiscard]] bool isOutputAvailable() const noexcept;

    // Tells whether the system is still opening the audio device, which happens on a thread of its own when the mixer starts and when an interruption ends, so a device that answers slowly or never never stalls the frames.
    [[nodiscard]] bool isOutputOpening() const noexcept;
    [[nodiscard]] OutputState getOutputState() const noexcept;
    [[nodiscard]] static std::string_view outputStateName(OutputState value) noexcept;

    // The seconds that the buffers of the open device hold between the mix and the speaker, 0 without a device.
    [[nodiscard]] float getOutputLatency() const noexcept;

    // Mixes the next frames into interleaved samples, or silence while the output is stopped. Only a mixer without a device that keeps no time renders this way, which tests and offline tools use.
    void render(std::span<float> samples);

    // Opens a tap on the master bus that holds `capacityFrames` frames between two reads and hears every frame the mix makes from then on, which is what the output plays, its mute included, or the mix that plays unheard without an output or during an interruption, and nothing while the output is suspended. Several taps hear the same frames. Throws `std::invalid_argument` for a capacity of 0 and `std::length_error` while `kMaxTaps` taps are open.
    [[nodiscard]] std::shared_ptr<Tap> openTap(std::size_t capacityFrames);

    // Opens a tap on the bus, which hears the sound of the bus alone, after its volume, its mute and its effects and before the bus above it changes it, and closes once the bus is removed. On `kMaster` it hears what the output plays.
    [[nodiscard]] std::shared_ptr<Tap> openTap(std::size_t capacityFrames, BusId bus);

    // Reports a bus that `addBus` added, besides one that takes the place of the bus of reloaded code and keeps its volume.
    core::Signal<BusId> busAdded;
    core::Signal<DeviceEvent> deviceEventReceived;
    core::Signal<AudioBuffering> bufferingChanged;
    core::Signal<const AudioPlaybackFailed&> playbackFailed;

    // Throw `std::invalid_argument` for the options of a play and the emitter that `play` and `setEmitter` refuse, so a caller that keeps them for later, such as a component, checks them when it takes them.
    static void requirePlayOptions(const PlayOptions& options);
    static void requireEmitter(const Emitter& emitter);
    static void requireFalloff(const Emitter::Falloff& falloff);

  private:
    static const PlayOptions kDefaultPlayOptions;
    static const MusicOptions kDefaultMusicOptions;

    static void requireFinite(float value, const char* name);
    static void requireShare(float value, const char* name);
    static void requireFade(float seconds);
    static void requirePitch(float value);
    static void requirePosition(math::Vec3 position);
    static void requireLoop(const PlayOptions& options, float duration, std::uint32_t sampleRate);
    [[nodiscard]] static std::uint64_t toFrame(float seconds, std::uint32_t sampleRate) noexcept;

    void moveEmitter(VoiceId id, Emitter::Space space, math::Vec3 position);
    void requireZone(const Zone& zone) const;

    std::unique_ptr<MixerState> state;
};

} // namespace haylen::audio
