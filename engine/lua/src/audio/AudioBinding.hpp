#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <exception>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "audio/AudioPlace.hpp"
#include "haylen/audio/Effect.hpp"
#include "haylen/audio/EffectObject.hpp"
#include "haylen/audio/Emitter.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/audio/Spatialization.hpp"
#include "haylen/audio/Waveform.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/EnumTable.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/net/RemoteFile.hpp"

struct lua_State;

namespace haylen::audio {
class Decoders;
class Sound;
} // namespace haylen::audio

namespace haylen::net {
class RemoteFiles;
}

namespace haylen::lua::audio {

// Installs `haylen.audio`, which plays sounds and music through the mixer buses, and the `Sound` and `Voice` classes.
class AudioBinding final {
  public:
    // A voice of the mixer, which `audio.play`, `audio.playMusic` and the audio streams of plugins return. It stays valid once the voice ended, and its calls then change nothing.
    struct Voice {
        HaylenHandle id = 0;

        friend bool operator==(const Voice&, const Voice&) = default;
    };

    // The options of a play with the effects that they name, which the mixer takes with the call that plays, while a request that never reaches the mixer lets go of them.
    struct PlayRequest {
        haylen::audio::MixerClient::PlayOptions options{};
        std::vector<haylen::audio::EffectObject> effects;
        std::vector<HaylenObject> taken;
    };

    // The samples of the raw bytes of `audio.newSound`, interleaved by channel: floats of 32 bits or whole numbers of 16 bits.
    enum class SampleFormat { Float32, Int16 };

    static constexpr std::array<std::string_view, 22> kPlayFields{"bus", "volume", "pitch", "pitchVariation", "pan", "lowFrequencySend", "loop", "fadeIn", "startAt", "x", "y", "position", "velocity", "direction", "cone", "falloff", "processMode", "effects", "priority", "loopStart", "loopEnd", "panningModel"};

    static void install(lua_State* L);

    // Reads the options of `audio.play` at `index`, which may only hold the fields given, such as the options that apply to the voices of streams.
    [[nodiscard]] static PlayRequest readPlayOptions(lua_State* L, int index, std::span<const std::string_view> fields);

    // Hands the effects of the request to its options, whose call of the mixer takes them.
    [[nodiscard]] static const haylen::audio::MixerClient::PlayOptions& takeEffects(PlayRequest& request);

    [[nodiscard]] static haylen::audio::MixerClient getClient(lua_State* L);

    // A place among the options of a sound under its key, which tells the space of the sound when the options hold it.
    struct NamedPlace {
        std::string_view key;
        const std::optional<AudioPlace>& place;
    };

    // Returns the space of a sound from the option `space`, from its places or from what it had before, and raises an error that names both when two of them disagree and one that says what to give when nothing tells it. The subject starts the sentence of the error.
    [[nodiscard]] static haylen::audio::Emitter::Space readSpace(const lua::Options& fields, std::string_view subject, std::initializer_list<NamedPlace> places, std::optional<haylen::audio::Emitter::Space> before = {});

    // Returns the bus of a name that the mixer makes from the start, such as `sfx`.
    [[nodiscard]] static HaylenHandle findBus(lua_State* L, std::string_view name);

  private:
    // The buses that voices and music play on unless their options name another.
    static constexpr std::string_view kEffectsBus = "sfx";
    static constexpr std::string_view kMusicBus = "music";
    static constexpr std::string_view kMasterBus = "master";
    static constexpr std::array<std::string_view, 3> kLimitFields{"voices", "cooldown", "steal"};
    static constexpr std::array<std::string_view, 7> kMusicFields{"bus", "volume", "fade", "loop", "startAt", "loopStart", "loopEnd"};
    static constexpr std::array<std::string_view, 4> kSoundFields{"stream", "format", "sampleRate", "channels"};
    static constexpr std::array<std::string_view, 3> kOpenStreamFields{"cacheSize", "readAhead", "timeout"};

    // The seconds of a remote sound that a read brings ahead of its voices unless the app asks for others.
    static constexpr double kDefaultReadAhead = 10.0;
    static constexpr std::array<std::string_view, 9> kSpatializationFields{"space", "model", "minDistance", "maxDistance", "rolloff", "panDistance", "doppler", "speedOfSound", "airAbsorption"};
    static constexpr std::array<std::string_view, 6> kEmitterFields{"space", "position", "velocity", "direction", "cone", "falloff"};
    static constexpr std::array<std::string_view, 4> kFalloffFields{"model", "minDistance", "maxDistance", "rolloff"};
    static constexpr std::array<std::string_view, 4> kConeFields{"innerAngle", "outerAngle", "outerGain", "outerHighGain"};
    static constexpr std::array<std::string_view, 2> kBusFields{"parent", "owner"};
    static constexpr std::array<std::string_view, 1> kStopFields{"fadeOut"};
    static constexpr std::array<std::string_view, 1> kBusVolumeFields{"fade"};
    static constexpr std::array<std::string_view, 2> kOcclusionFields{"direct", "reverb"};

    // The effects of a chain that the mixer writes, and the failure of a write, which the call raises once the mixer returns.
    struct EffectList {
        std::vector<std::shared_ptr<haylen::audio::Effect>> effects;
        bool foreign = false;
        std::exception_ptr failure;
    };

    static void collectEffect(void* user, const void* item) noexcept;

    // What a bus plays, as the mixer writes it, with a name that outlives the write.
    struct BusEntry {
        std::string name;
        std::uint32_t voices = 0;
        std::uint32_t playing = 0;
        std::uint32_t paused = 0;
        bool processing = false;
    };

    // The buses that the mixer writes, and the failure of a write, which the call raises once the mixer returns.
    struct BusList {
        std::vector<BusEntry> buses;
        std::exception_ptr failure;
    };

    static void collectBus(void* user, const void* item) noexcept;

    // The emitters that the mixer writes, with the failure of a write as `BusList` keeps it.
    struct EmitterList {
        std::vector<haylen::audio::Emitter> emitters;
        std::exception_ptr failure;
    };

    static void collectEmitter(void* user, const void* item) noexcept;

    // Pushes the effects that the mixer listed as a Lua list of their classes.
    static void pushEffects(lua_State* L, EffectList& list);

    // Reads the table of a cone on top of the stack, whose keys it leaves out keep the angles that sound the same in every direction.
    [[nodiscard]] static haylen::audio::Emitter::Cone readCone(lua_State* L);

    // The fade of a voice as a table names it, whose keys that it leaves out take the settings that the space of the voice has when `makeFalloff` completes it.
    struct FalloffFields {
        std::optional<haylen::audio::Spatialization::Model> model{};
        std::optional<float> minDistance{};
        std::optional<float> maxDistance{};
        std::optional<float> rolloff{};
    };
    [[nodiscard]] static FalloffFields readFalloff(lua_State* L);
    [[nodiscard]] static haylen::audio::Emitter::Falloff makeFalloff(lua_State* L, const FalloffFields& fields, haylen::audio::Emitter::Space space);
    [[nodiscard]] static haylen::audio::Emitter readEmitter(lua_State* L, int index);
    static void pushEmitter(lua_State* L, const haylen::audio::Emitter& value);

    static int newSound(lua_State* L);
    static int openStreamAsync(lua_State* L);

    // Opens the sound of a file of the network on the I/O pool once its server answered, turning the seconds of the read-ahead into bytes of a file of ranges by its bitrate.
    [[nodiscard]] static haylen::audio::Sound openRemote(const std::shared_ptr<haylen::net::RemoteFiles>& files, const std::shared_ptr<haylen::net::RemoteFile>& file, const haylen::audio::Decoders& decoders, const haylen::net::RemoteFile::Options& options, double readAhead);

    // Reads samples of a type from the bytes of a Lua string, which may lie anywhere in memory.
    template <typename Sample> [[nodiscard]] static std::vector<Sample> readSamples(std::string_view bytes);

    static int play(lua_State* L);
    static int setLimit(lua_State* L);
    static int limit(lua_State* L);
    static int seedVariation(lua_State* L);
    // Reads the seconds of the one option that a call takes, which an absent table leaves at the fallback.
    [[nodiscard]] static float readFade(lua_State* L, int index, std::span<const std::string_view, 1> field, float fallback);

    static int stopAll(lua_State* L);
    static int voiceCount(lua_State* L);
    static int pauseAll(lua_State* L);
    static int resumeAll(lua_State* L);
    static int interrupted(lua_State* L);
    static int playMusic(lua_State* L);
    static int stopMusic(lua_State* L);
    static int music(lua_State* L);
    static int addBus(lua_State* L);
    static int removeBus(lua_State* L);
    static int setBusVolume(lua_State* L);
    static int busVolume(lua_State* L);
    static int setBusMuted(lua_State* L);
    static int busMuted(lua_State* L);
    static int setBusProcessMode(lua_State* L);
    static int busProcessMode(lua_State* L);
    static int setBusPanningModel(lua_State* L);
    static int busPanningModel(lua_State* L);
    static int headphones(lua_State* L);
    static int addBusEffect(lua_State* L);
    static int removeBusEffect(lua_State* L);
    static int busEffects(lua_State* L);
    static int buses(lua_State* L);
    static int busStats(lua_State* L);
    static int emitters(lua_State* L);
    // Pushes an event of a voice as a table with the `Voice` itself, so a script compares it with the one that it plays.
    static void pushBuffering(lua_State* L, const haylen::audio::Mixer::AudioBuffering& event);
    static void pushPlaybackFailed(lua_State* L, const haylen::audio::Mixer::AudioPlaybackFailed& event);

    static int setListener(lua_State* L);
    static int shiftOrigin(lua_State* L);
    static int listener(lua_State* L);
    static int setSpatialization(lua_State* L);
    static int spatialization(lua_State* L);
    static int distanceGain(lua_State* L);
    static int sampleRate(lua_State* L);
    static int channels(lua_State* L);
    static int channelLayout(lua_State* L);
    static int hasDevice(lua_State* L);
    static int outputAvailable(lua_State* L);
    static int outputOpening(lua_State* L);
    static int outputState(lua_State* L);
    static int outputLatency(lua_State* L);
    static int outputMuted(lua_State* L);
    static int restartOutput(lua_State* L);
    static int setBackground(lua_State* L);
    static int background(lua_State* L);
    static int setHoldingPlays(lua_State* L);
    static int holdingPlays(lua_State* L);

    static int soundChannels(lua_State* L);
    static int soundSampleRate(lua_State* L);
    static int soundFrameCount(lua_State* L);
    static int soundStreamed(lua_State* L);
    static int soundSeekable(lua_State* L);
    static int soundDuration(lua_State* L);
    static int soundWaveformAsync(lua_State* L);
    // Pushes a waveform as the table of the lists `low` and `high`, one number of each for every column.
    static void pushWaveform(lua_State* L, const haylen::audio::Waveform& waveform);
    static int open(lua_State* L);

    [[nodiscard]] static HaylenHandle checkVoice(lua_State* L);
    static int getVoiceId(lua_State* L);
    static int getVoiceVolume(lua_State* L);
    static int setVoiceVolume(lua_State* L);
    static int getVoicePitch(lua_State* L);
    static int setVoicePitch(lua_State* L);
    static int getVoicePan(lua_State* L);
    static int setVoicePan(lua_State* L);
    static int getVoiceLowFrequencySend(lua_State* L);
    static int setVoiceLowFrequencySend(lua_State* L);
    static int getVoicePanningModel(lua_State* L);
    static int setVoicePanningModel(lua_State* L);
    static int getVoiceOcclusion(lua_State* L);
    static int setVoiceOcclusion(lua_State* L);
    static int getVoiceBus(lua_State* L);
    static int setVoiceBus(lua_State* L);
    static int getVoiceSend(lua_State* L);
    static int setVoiceSend(lua_State* L);
    static int getVoicePosition(lua_State* L);
    static int setVoicePosition(lua_State* L);

    [[nodiscard]] static std::optional<haylen::audio::Emitter> findEmitter(lua_State* L, HaylenHandle voice);

    // Whether the value at the index is a table that holds a `z`, by name or third in its list, which places a voice in the world of a 3D scene.
    static int getVoiceEmitter(lua_State* L);
    static int setVoiceEmitter(lua_State* L);
    static int getVoiceCursor(lua_State* L);
    static int setVoiceCursor(lua_State* L);
    static int isVoicePaused(lua_State* L);
    static int isVoiceActive(lua_State* L);
    static int getVoiceProcessMode(lua_State* L);
    static int getVoiceSpatialMix(lua_State* L);
    static int getVoiceEffects(lua_State* L);
    static int stopVoice(lua_State* L);
    static int pauseVoice(lua_State* L);
    static int resumeVoice(lua_State* L);
    static int addVoiceEffect(lua_State* L);
    static int removeVoiceEffect(lua_State* L);
};

} // namespace haylen::lua::audio

namespace haylen::lua {

template <> struct Type<haylen::lua::audio::AudioBinding::Voice> {
    static constexpr const char* kName = "haylen.Voice";
    using Storage = haylen::lua::audio::AudioBinding::Voice;
};

} // namespace haylen::lua

namespace haylen::core {

template <> struct EnumNames<haylen::lua::audio::AudioBinding::SampleFormat> : EnumTable<haylen::lua::audio::AudioBinding::SampleFormat> {
    static constexpr std::array<Entry, 2> kNames{{{"float32", Value::Float32}, {"int16", Value::Int16}}};
};

} // namespace haylen::core
