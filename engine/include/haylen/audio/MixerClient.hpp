// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `94d14cfcd4e6626e83099d28b33a79809ac1f23ebfa68e814cd3d51a45b3e756`.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/audio/EffectClient.hpp"
#include "haylen/audio/SoundClient.hpp"
#include "haylen/audio/SoundStreamClient.hpp"
#include "haylen/audio/SpatializerClient.hpp"
#include "haylen/audio/TapClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAudio.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/platform/AudioRouteClient.hpp"

namespace haylen::audio {

// The client of the service `haylen.audio.Mixer`, which calls the table of its provider. The mixer of an app, which every sound, video and theme plays through, so a plugin that provides it with a mixer of its own, such as one that mixes through another audio library, keeps every part of the engine and `haylen.audio` playing. The buses `master`, `music`, `sfx`, `ui` and `ambience` exist from the start, and a call with a voice that already ended changes nothing and answers what an ended voice has.
class MixerClient final {
  public:
    // How a positional voice sounds from its place.
    enum class PanningModel : std::uint32_t {
        Inherit,
        Auto,
        Speakers,
        Hrtf,
    };

    // What the output of the mixer does.
    enum class OutputState : std::uint32_t {
        Running,
        Locked,
        Suspended,
        Unavailable,
    };

    // Which voice of a sound a play beyond its limit of voices stops.
    enum class Steal : std::uint32_t {
        Oldest,
        Quietest,
        None,
    };

    // Whether the voices of a bus hold the audio session of the app while they play.
    enum class BusSession : std::uint32_t {
        Hold,
        Leave,
    };

    // The shape of the area of a zone.
    enum class ZoneShape : std::uint32_t {
        Box,
        Sphere,
    };

    // The speaker that a channel of the mix plays to.
    enum class Speaker : std::uint32_t {
        Mono,
        FrontLeft,
        FrontRight,
        FrontCenter,
        LowFrequency,
        BackLeft,
        BackRight,
        BackCenter,
        SideLeft,
        SideRight,
        Other,
    };

    // What a tap hears and holds.
    struct TapOptions {
        static constexpr std::uint64_t kType = HAYLEN_AUDIO_MIXER_TAP_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.audio.Mixer.TapOptions";

        std::uint32_t capacityFrames{};
        HaylenHandle bus{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioMixerTapOptions toC(const TapOptions& value) noexcept {
            HaylenAudioMixerTapOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.capacityFrames = value.capacityFrames;
            result.bus = value.bus;
            return result;
        }
        [[nodiscard]] static TapOptions fromC(const HaylenAudioMixerTapOptions& value) noexcept {
            TapOptions result;
            result.capacityFrames = value.capacityFrames;
            result.bus = value.bus;
            result.next = value.header.next;
            return result;
        }
    };

    // How a voice plays.
    struct PlayOptions {
        static constexpr std::uint64_t kType = HAYLEN_AUDIO_MIXER_PLAY_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.audio.Mixer.PlayOptions";

        HaylenHandle bus{};
        float volume{};
        float pitch{};
        float pitchVariation{};
        float pan{};
        float lowFrequencySend{};
        bool loop{};
        float fadeIn{};
        float startAt{};
        bool positional{};
        SpatializerClient::Emitter emitter{};
        haylen::core::ProcessMode processMode{};
        std::span<const HaylenObject> effects{};
        std::uint32_t priority{};
        float loopStart{};
        float loopEnd{};
        MixerClient::PanningModel panningModel{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioMixerPlayOptions toC(const PlayOptions& value) noexcept {
            HaylenAudioMixerPlayOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.bus = value.bus;
            result.volume = value.volume;
            result.pitch = value.pitch;
            result.pitchVariation = value.pitchVariation;
            result.pan = value.pan;
            result.lowFrequencySend = value.lowFrequencySend;
            result.loop = value.loop;
            result.fadeIn = value.fadeIn;
            result.startAt = value.startAt;
            result.positional = value.positional;
            result.emitter = SpatializerClient::Emitter::toC(value.emitter);
            result.processMode = static_cast<std::uint32_t>(value.processMode);
            result.effects = value.effects.data();
            result.effectsCount = value.effects.size();
            result.priority = value.priority;
            result.loopStart = value.loopStart;
            result.loopEnd = value.loopEnd;
            result.panningModel = static_cast<std::uint32_t>(value.panningModel);
            return result;
        }
        [[nodiscard]] static PlayOptions fromC(const HaylenAudioMixerPlayOptions& value) noexcept {
            PlayOptions result;
            result.bus = value.bus;
            result.volume = value.volume;
            result.pitch = value.pitch;
            result.pitchVariation = value.pitchVariation;
            result.pan = value.pan;
            result.lowFrequencySend = value.lowFrequencySend;
            result.loop = value.loop;
            result.fadeIn = value.fadeIn;
            result.startAt = value.startAt;
            result.positional = value.positional;
            result.emitter = SpatializerClient::Emitter::fromC(value.emitter);
            result.processMode = static_cast<haylen::core::ProcessMode>(value.processMode);
            result.effects = value.effectsCount == 0 ? std::span<const HaylenObject>() : std::span<const HaylenObject>(value.effects, value.effectsCount);
            result.priority = value.priority;
            result.loopStart = value.loopStart;
            result.loopEnd = value.loopEnd;
            result.panningModel = static_cast<MixerClient::PanningModel>(value.panningModel);
            result.next = value.header.next;
            return result;
        }
    };

    // How a music track plays.
    struct MusicOptions {
        static constexpr std::uint64_t kType = HAYLEN_AUDIO_MIXER_MUSIC_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.audio.Mixer.MusicOptions";

        HaylenHandle bus{};
        float volume{};
        float fade{};
        bool loop{};
        float startAt{};
        float loopStart{};
        float loopEnd{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioMixerMusicOptions toC(const MusicOptions& value) noexcept {
            HaylenAudioMixerMusicOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.bus = value.bus;
            result.volume = value.volume;
            result.fade = value.fade;
            result.loop = value.loop;
            result.startAt = value.startAt;
            result.loopStart = value.loopStart;
            result.loopEnd = value.loopEnd;
            return result;
        }
        [[nodiscard]] static MusicOptions fromC(const HaylenAudioMixerMusicOptions& value) noexcept {
            MusicOptions result;
            result.bus = value.bus;
            result.volume = value.volume;
            result.fade = value.fade;
            result.loop = value.loop;
            result.startAt = value.startAt;
            result.loopStart = value.loopStart;
            result.loopEnd = value.loopEnd;
            result.next = value.header.next;
            return result;
        }
    };

    // The voices that one sound plays at once and the seconds of app time between two of its plays, which a limit of no voices and no cooldown removes.
    struct Limit {
        static constexpr std::uint64_t kType = HAYLEN_AUDIO_MIXER_LIMIT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.audio.Mixer.Limit";

        std::uint32_t voices{};
        float cooldown{};
        MixerClient::Steal steal{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioMixerLimit toC(const Limit& value) noexcept {
            HaylenAudioMixerLimit result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.voices = value.voices;
            result.cooldown = value.cooldown;
            result.steal = static_cast<std::uint32_t>(value.steal);
            return result;
        }
        [[nodiscard]] static Limit fromC(const HaylenAudioMixerLimit& value) noexcept {
            Limit result;
            result.voices = value.voices;
            result.cooldown = value.cooldown;
            result.steal = static_cast<MixerClient::Steal>(value.steal);
            result.next = value.header.next;
            return result;
        }
    };

    // What lies between a positional voice and the listener, such as a wall or a door, each share from 0 to 1. The direct share lowers the voice and muffles its highs more, so 1 silences what the listener hears straight from it, and the reverb share lowers its sends to the buses of rooms.
    struct Occlusion {
        static constexpr std::uint64_t kType = HAYLEN_AUDIO_MIXER_OCCLUSION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.audio.Mixer.Occlusion";

        float direct{};
        float reverb{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioMixerOcclusion toC(const Occlusion& value) noexcept {
            HaylenAudioMixerOcclusion result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.direct = value.direct;
            result.reverb = value.reverb;
            return result;
        }
        [[nodiscard]] static Occlusion fromC(const HaylenAudioMixerOcclusion& value) noexcept {
            Occlusion result;
            result.direct = value.direct;
            result.reverb = value.reverb;
            result.next = value.header.next;
            return result;
        }
    };

    // An area of one space that changes the positional voices inside it, such as a cave or a hall, by routing them to its bus, sending them to its reverb bus, or both.
    struct Zone {
        static constexpr std::uint64_t kType = HAYLEN_AUDIO_MIXER_ZONE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.audio.Mixer.Zone";

        SpatializerClient::Space space{};
        MixerClient::ZoneShape shape{};
        haylen::math::Vec3 center{};
        haylen::math::Vec3 halfExtents{};
        float radius{};
        haylen::math::Quat rotation{};
        float blend{};
        HaylenHandle bus{};
        HaylenHandle reverbBus{};
        float send{};
        std::int32_t priority{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioMixerZone toC(const Zone& value) noexcept {
            HaylenAudioMixerZone result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.space = static_cast<std::uint32_t>(value.space);
            result.shape = static_cast<std::uint32_t>(value.shape);
            result.center = haylen::core::ContractValues::toC(value.center);
            result.halfExtents = haylen::core::ContractValues::toC(value.halfExtents);
            result.radius = value.radius;
            result.rotation = haylen::core::ContractValues::toC(value.rotation);
            result.blend = value.blend;
            result.bus = value.bus;
            result.reverbBus = value.reverbBus;
            result.send = value.send;
            result.priority = value.priority;
            return result;
        }
        [[nodiscard]] static Zone fromC(const HaylenAudioMixerZone& value) noexcept {
            Zone result;
            result.space = static_cast<SpatializerClient::Space>(value.space);
            result.shape = static_cast<MixerClient::ZoneShape>(value.shape);
            result.center = haylen::core::ContractValues::fromC(value.center);
            result.halfExtents = haylen::core::ContractValues::fromC(value.halfExtents);
            result.radius = value.radius;
            result.rotation = haylen::core::ContractValues::fromC(value.rotation);
            result.blend = value.blend;
            result.bus = value.bus;
            result.reverbBus = value.reverbBus;
            result.send = value.send;
            result.priority = value.priority;
            result.next = value.header.next;
            return result;
        }
    };

    // How a bus is made.
    struct BusOptions {
        static constexpr std::uint64_t kType = HAYLEN_AUDIO_MIXER_BUS_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.audio.Mixer.BusOptions";

        std::string_view name{};
        HaylenHandle parent{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioMixerBusOptions toC(const BusOptions& value) noexcept {
            HaylenAudioMixerBusOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.parent = value.parent;
            return result;
        }
        [[nodiscard]] static BusOptions fromC(const HaylenAudioMixerBusOptions& value) noexcept {
            BusOptions result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.parent = value.parent;
            result.next = value.header.next;
            return result;
        }
    };

    // One effect of a chain of effects.
    struct EffectEntry {
        static constexpr std::uint64_t kType = HAYLEN_AUDIO_MIXER_EFFECT_ENTRY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.audio.Mixer.EffectEntry";

        EffectClient effect{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioMixerEffectEntry toC(const EffectEntry& value) noexcept {
            HaylenAudioMixerEffectEntry result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.effect = value.effect.getObject();
            return result;
        }
        [[nodiscard]] static EffectEntry fromC(const HaylenAudioMixerEffectEntry& value) noexcept {
            EffectEntry result;
            result.effect = EffectClient(value.effect);
            result.next = value.header.next;
            return result;
        }
    };

    // What a bus plays now.
    struct BusStats {
        static constexpr std::uint64_t kType = HAYLEN_AUDIO_MIXER_BUS_STATS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.audio.Mixer.BusStats";

        HaylenHandle bus{};
        std::string_view name{};
        std::uint32_t voices{};
        std::uint32_t playing{};
        std::uint32_t paused{};
        bool processing{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioMixerBusStats toC(const BusStats& value) noexcept {
            HaylenAudioMixerBusStats result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.bus = value.bus;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.voices = value.voices;
            result.playing = value.playing;
            result.paused = value.paused;
            result.processing = value.processing;
            return result;
        }
        [[nodiscard]] static BusStats fromC(const HaylenAudioMixerBusStats& value) noexcept {
            BusStats result;
            result.bus = value.bus;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.voices = value.voices;
            result.playing = value.playing;
            result.paused = value.paused;
            result.processing = value.processing;
            result.next = value.header.next;
            return result;
        }
    };

    // The format of the mix.
    struct Format {
        static constexpr std::uint64_t kType = HAYLEN_AUDIO_MIXER_FORMAT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.audio.Mixer.Format";

        std::uint32_t sampleRate{};
        std::uint32_t channels{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioMixerFormat toC(const Format& value) noexcept {
            HaylenAudioMixerFormat result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.sampleRate = value.sampleRate;
            result.channels = value.channels;
            return result;
        }
        [[nodiscard]] static Format fromC(const HaylenAudioMixerFormat& value) noexcept {
            Format result;
            result.sampleRate = value.sampleRate;
            result.channels = value.channels;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.audio.Mixer";

    MixerClient() = default;
    explicit MixerClient(HaylenObject object) noexcept : table(static_cast<const HaylenAudioMixerTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle play(SoundClient sound, const MixerClient::PlayOptions& options) const {
        const HaylenAudioMixerPlayOptions optionsValue = MixerClient::PlayOptions::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->play(self, sound.getObject(), &optionsValue, &result, failure.getError());
        failure.check(code, kName, "play");
        return result;
    }

    [[nodiscard]] HaylenHandle playMusic(SoundClient sound, const MixerClient::MusicOptions& options) const {
        const HaylenAudioMixerMusicOptions optionsValue = MixerClient::MusicOptions::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->playMusic(self, sound.getObject(), &optionsValue, &result, failure.getError());
        failure.check(code, kName, "playMusic");
        return result;
    }

    [[nodiscard]] SoundClient getMusic() const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getMusic(self, &result, failure.getError());
        failure.check(code, kName, "getMusic");
        failure.requireWhole<SoundClient>(result, kName, "getMusic");
        return SoundClient(result);
    }

    [[nodiscard]] HaylenHandle playStream(SoundStreamClient stream, const MixerClient::PlayOptions& options) const {
        const HaylenAudioMixerPlayOptions optionsValue = MixerClient::PlayOptions::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->playStream(self, stream.getObject(), &optionsValue, &result, failure.getError());
        failure.check(code, kName, "playStream");
        return result;
    }

    void stopMusic(float fadeOut) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->stopMusic(self, fadeOut, failure.getError());
        failure.check(code, kName, "stopMusic");
    }

    void stop(HaylenHandle voice, float fadeOut) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->stop(self, voice, fadeOut, failure.getError());
        failure.check(code, kName, "stop");
    }

    void stopAll(float fadeOut) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->stopAll(self, fadeOut, failure.getError());
        failure.check(code, kName, "stopAll");
    }

    void pause(HaylenHandle voice) const noexcept {
        table->pause(self, voice);
    }

    void resume(HaylenHandle voice) const noexcept {
        table->resume(self, voice);
    }

    [[nodiscard]] bool isPaused(HaylenHandle voice) const noexcept {
        return table->isPaused(self, voice);
    }

    [[nodiscard]] bool isActive(HaylenHandle voice) const noexcept {
        return table->isActive(self, voice);
    }

    [[nodiscard]] haylen::core::ProcessMode getProcessMode(HaylenHandle voice) const noexcept {
        return static_cast<haylen::core::ProcessMode>(table->getProcessMode(self, voice));
    }

    void setVolume(HaylenHandle voice, float volume) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setVolume(self, voice, volume, failure.getError());
        failure.check(code, kName, "setVolume");
    }

    [[nodiscard]] float getVolume(HaylenHandle voice) const noexcept {
        return table->getVolume(self, voice);
    }

    void setPitch(HaylenHandle voice, float pitch) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setPitch(self, voice, pitch, failure.getError());
        failure.check(code, kName, "setPitch");
    }

    [[nodiscard]] float getPitch(HaylenHandle voice) const noexcept {
        return table->getPitch(self, voice);
    }

    void setPan(HaylenHandle voice, float pan) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setPan(self, voice, pan, failure.getError());
        failure.check(code, kName, "setPan");
    }

    [[nodiscard]] float getPan(HaylenHandle voice) const noexcept {
        return table->getPan(self, voice);
    }

    void setLowFrequencySend(HaylenHandle voice, float send) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setLowFrequencySend(self, voice, send, failure.getError());
        failure.check(code, kName, "setLowFrequencySend");
    }

    [[nodiscard]] float getLowFrequencySend(HaylenHandle voice) const noexcept {
        return table->getLowFrequencySend(self, voice);
    }

    void setEmitter(HaylenHandle voice, const SpatializerClient::Emitter& emitter) const {
        const HaylenAudioSpatializerEmitter emitterValue = SpatializerClient::Emitter::toC(emitter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setEmitter(self, voice, &emitterValue, failure.getError());
        failure.check(code, kName, "setEmitter");
    }

    [[nodiscard]] SpatializerClient::Emitter getEmitter(HaylenHandle voice) const {
        HaylenAudioSpatializerEmitter result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getEmitter(self, voice, &result, failure.getError());
        failure.check(code, kName, "getEmitter");
        return SpatializerClient::Emitter::fromC(result);
    }

    void setPanningModel(HaylenHandle voice, MixerClient::PanningModel model) const noexcept {
        table->setPanningModel(self, voice, static_cast<std::uint32_t>(model));
    }

    [[nodiscard]] MixerClient::PanningModel getPanningModel(HaylenHandle voice) const noexcept {
        return static_cast<MixerClient::PanningModel>(table->getPanningModel(self, voice));
    }

    [[nodiscard]] SpatializerClient::SpatialMix getSpatialMix(HaylenHandle voice) const {
        HaylenAudioSpatializerSpatialMix result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getSpatialMix(self, voice, &result, failure.getError());
        failure.check(code, kName, "getSpatialMix");
        return SpatializerClient::SpatialMix::fromC(result);
    }

    void setTime(HaylenHandle voice, float seconds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setTime(self, voice, seconds, failure.getError());
        failure.check(code, kName, "setTime");
    }

    [[nodiscard]] double getTime(HaylenHandle voice) const noexcept {
        return table->getTime(self, voice);
    }

    void addEffect(HaylenHandle voice, EffectClient effect) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addEffect(self, voice, effect.getObject(), failure.getError());
        failure.check(code, kName, "addEffect");
    }

    void removeEffect(HaylenHandle voice, EffectClient effect) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeEffect(self, voice, effect.getObject(), failure.getError());
        failure.check(code, kName, "removeEffect");
    }

    void listEffects(HaylenHandle voice, HaylenSink effects) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listEffects(self, voice, effects, failure.getError());
        failure.check(code, kName, "listEffects");
    }

    void setOcclusion(HaylenHandle voice, const MixerClient::Occlusion& occlusion) const {
        const HaylenAudioMixerOcclusion occlusionValue = MixerClient::Occlusion::toC(occlusion);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setOcclusion(self, voice, &occlusionValue, failure.getError());
        failure.check(code, kName, "setOcclusion");
    }

    [[nodiscard]] MixerClient::Occlusion getOcclusion(HaylenHandle voice) const noexcept {
        HaylenAudioMixerOcclusion result{};
        table->getOcclusion(self, voice, &result);
        return MixerClient::Occlusion::fromC(result);
    }

    void setSend(HaylenHandle voice, HaylenHandle bus, float level) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setSend(self, voice, bus, level, failure.getError());
        failure.check(code, kName, "setSend");
    }

    [[nodiscard]] float getSend(HaylenHandle voice, HaylenHandle bus) const {
        float result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getSend(self, voice, bus, &result, failure.getError());
        failure.check(code, kName, "getSend");
        return result;
    }

    void setVoiceBus(HaylenHandle voice, HaylenHandle bus) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setVoiceBus(self, voice, bus, failure.getError());
        failure.check(code, kName, "setVoiceBus");
    }

    [[nodiscard]] HaylenHandle getVoiceBus(HaylenHandle voice) const noexcept {
        return table->getVoiceBus(self, voice);
    }

    HaylenHandle addZone(const MixerClient::Zone& zone, HaylenOwner owner) const {
        const HaylenAudioMixerZone zoneValue = MixerClient::Zone::toC(zone);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addZone(self, &zoneValue, owner, &result, failure.getError());
        failure.check(code, kName, "addZone");
        return result;
    }

    void setZone(HaylenHandle zone, const MixerClient::Zone& value) const {
        const HaylenAudioMixerZone valueValue = MixerClient::Zone::toC(value);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setZone(self, zone, &valueValue, failure.getError());
        failure.check(code, kName, "setZone");
    }

    [[nodiscard]] MixerClient::Zone getZone(HaylenHandle zone) const {
        HaylenAudioMixerZone result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getZone(self, zone, &result, failure.getError());
        failure.check(code, kName, "getZone");
        return MixerClient::Zone::fromC(result);
    }

    void removeZone(HaylenHandle zone) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeZone(self, zone, failure.getError());
        failure.check(code, kName, "removeZone");
    }

    void setLimit(SoundClient sound, const MixerClient::Limit& limit) const {
        const HaylenAudioMixerLimit limitValue = MixerClient::Limit::toC(limit);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setLimit(self, sound.getObject(), &limitValue, failure.getError());
        failure.check(code, kName, "setLimit");
    }

    [[nodiscard]] MixerClient::Limit getLimit(SoundClient sound) const {
        HaylenAudioMixerLimit result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getLimit(self, sound.getObject(), &result, failure.getError());
        failure.check(code, kName, "getLimit");
        return MixerClient::Limit::fromC(result);
    }

    void seedVariation(std::uint64_t seed) const noexcept {
        table->seedVariation(self, seed);
    }

    [[nodiscard]] std::uint32_t getVoiceCount() const noexcept {
        return table->getVoiceCount(self);
    }

    [[nodiscard]] bool isPlaying() const noexcept {
        return table->isPlaying(self);
    }

    void pauseAll() const noexcept {
        table->pauseAll(self);
    }

    void resumeAll() const noexcept {
        table->resumeAll(self);
    }

    void setHoldingPlays(bool holding) const noexcept {
        table->setHoldingPlays(self, holding);
    }

    [[nodiscard]] bool isHoldingPlays() const noexcept {
        return table->isHoldingPlays(self);
    }

    HaylenHandle addBus(const MixerClient::BusOptions& options, HaylenOwner owner) const {
        const HaylenAudioMixerBusOptions optionsValue = MixerClient::BusOptions::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addBus(self, &optionsValue, owner, &result, failure.getError());
        failure.check(code, kName, "addBus");
        return result;
    }

    void removeBus(HaylenHandle bus) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeBus(self, bus, failure.getError());
        failure.check(code, kName, "removeBus");
    }

    [[nodiscard]] HaylenHandle findBus(std::string_view name) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->findBus(self, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "findBus");
        return result;
    }

    [[nodiscard]] std::string_view getBusName(HaylenHandle bus) const {
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getBusName(self, bus, &result, failure.getError());
        failure.check(code, kName, "getBusName");
        return haylen::core::ContractValues::fromC(result);
    }

    void readBuses(HaylenSink buses) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readBuses(self, buses, failure.getError());
        failure.check(code, kName, "readBuses");
    }

    void readEmitters(HaylenSink emitters) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readEmitters(self, emitters, failure.getError());
        failure.check(code, kName, "readEmitters");
    }

    void setBusVolume(HaylenHandle bus, float volume, float fadeSeconds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setBusVolume(self, bus, volume, fadeSeconds, failure.getError());
        failure.check(code, kName, "setBusVolume");
    }

    [[nodiscard]] float getBusVolume(HaylenHandle bus) const {
        float result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getBusVolume(self, bus, &result, failure.getError());
        failure.check(code, kName, "getBusVolume");
        return result;
    }

    void muteBus(HaylenHandle bus) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->muteBus(self, bus, failure.getError());
        failure.check(code, kName, "muteBus");
    }

    void unmuteBus(HaylenHandle bus) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->unmuteBus(self, bus, failure.getError());
        failure.check(code, kName, "unmuteBus");
    }

    [[nodiscard]] bool isBusMuted(HaylenHandle bus) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->isBusMuted(self, bus, &result, failure.getError());
        failure.check(code, kName, "isBusMuted");
        return result;
    }

    void setBusSession(HaylenHandle bus, MixerClient::BusSession session) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setBusSession(self, bus, static_cast<std::uint32_t>(session), failure.getError());
        failure.check(code, kName, "setBusSession");
    }

    [[nodiscard]] MixerClient::BusSession getBusSession(HaylenHandle bus) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getBusSession(self, bus, &result, failure.getError());
        failure.check(code, kName, "getBusSession");
        return static_cast<MixerClient::BusSession>(result);
    }

    [[nodiscard]] bool isHoldingSession() const noexcept {
        return table->isHoldingSession(self);
    }

    void setBusProcessMode(HaylenHandle bus, haylen::core::ProcessMode mode) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setBusProcessMode(self, bus, static_cast<std::uint32_t>(mode), failure.getError());
        failure.check(code, kName, "setBusProcessMode");
    }

    [[nodiscard]] haylen::core::ProcessMode getBusProcessMode(HaylenHandle bus) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getBusProcessMode(self, bus, &result, failure.getError());
        failure.check(code, kName, "getBusProcessMode");
        return static_cast<haylen::core::ProcessMode>(result);
    }

    void setBusPanningModel(HaylenHandle bus, MixerClient::PanningModel model) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setBusPanningModel(self, bus, static_cast<std::uint32_t>(model), failure.getError());
        failure.check(code, kName, "setBusPanningModel");
    }

    [[nodiscard]] MixerClient::PanningModel getBusPanningModel(HaylenHandle bus) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getBusPanningModel(self, bus, &result, failure.getError());
        failure.check(code, kName, "getBusPanningModel");
        return static_cast<MixerClient::PanningModel>(result);
    }

    void addBusEffect(HaylenHandle bus, EffectClient effect) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addBusEffect(self, bus, effect.getObject(), failure.getError());
        failure.check(code, kName, "addBusEffect");
    }

    void removeBusEffect(HaylenHandle bus, EffectClient effect) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeBusEffect(self, bus, effect.getObject(), failure.getError());
        failure.check(code, kName, "removeBusEffect");
    }

    void listBusEffects(HaylenHandle bus, HaylenSink effects) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listBusEffects(self, bus, effects, failure.getError());
        failure.check(code, kName, "listBusEffects");
    }

    void setListener(const SpatializerClient::Listener& listener) const {
        const HaylenAudioSpatializerListener listenerValue = SpatializerClient::Listener::toC(listener);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setListener(self, &listenerValue, failure.getError());
        failure.check(code, kName, "setListener");
    }

    [[nodiscard]] SpatializerClient::Listener getListener() const noexcept {
        HaylenAudioSpatializerListener result{};
        table->getListener(self, &result);
        return SpatializerClient::Listener::fromC(result);
    }

    void shiftOrigin(haylen::math::DVec3 offset) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->shiftOrigin(self, haylen::core::ContractValues::toC(offset), failure.getError());
        failure.check(code, kName, "shiftOrigin");
    }

    void setSpatialization(SpatializerClient::Space space, const SpatializerClient::Spatialization& settings) const {
        const HaylenAudioSpatializerSpatialization settingsValue = SpatializerClient::Spatialization::toC(settings);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setSpatialization(self, static_cast<std::uint32_t>(space), &settingsValue, failure.getError());
        failure.check(code, kName, "setSpatialization");
    }

    [[nodiscard]] SpatializerClient::Spatialization getSpatialization(SpatializerClient::Space space) const noexcept {
        HaylenAudioSpatializerSpatialization result{};
        table->getSpatialization(self, static_cast<std::uint32_t>(space), &result);
        return SpatializerClient::Spatialization::fromC(result);
    }

    void setSpatializer(SpatializerClient spatializer, HaylenOwner owner) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setSpatializer(self, spatializer.getObject(), owner, failure.getError());
        failure.check(code, kName, "setSpatializer");
    }

    void setHrtfSet(std::span<const std::byte> data) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setHrtfSet(self, haylen::core::ContractValues::toC(data), failure.getError());
        failure.check(code, kName, "setHrtfSet");
    }

    [[nodiscard]] std::span<const std::byte> getHrtfSet() const {
        HaylenBytes result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getHrtfSet(self, &result, failure.getError());
        failure.check(code, kName, "getHrtfSet");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] haylen::platform::AudioRouteClient::Headphones getHeadphones() const noexcept {
        return static_cast<haylen::platform::AudioRouteClient::Headphones>(table->getHeadphones(self));
    }

    [[nodiscard]] MixerClient::Format getFormat() const noexcept {
        HaylenAudioMixerFormat result{};
        table->getFormat(self, &result);
        return MixerClient::Format::fromC(result);
    }

    [[nodiscard]] MixerClient::Speaker getSpeaker(std::uint32_t channel) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getSpeaker(self, channel, &result, failure.getError());
        failure.check(code, kName, "getSpeaker");
        return static_cast<MixerClient::Speaker>(result);
    }

    [[nodiscard]] bool hasDevice() const noexcept {
        return table->hasDevice(self);
    }

    [[nodiscard]] bool isOutputAvailable() const noexcept {
        return table->isOutputAvailable(self);
    }

    [[nodiscard]] bool isOutputOpening() const noexcept {
        return table->isOutputOpening(self);
    }

    [[nodiscard]] MixerClient::OutputState getOutputState() const noexcept {
        return static_cast<MixerClient::OutputState>(table->getOutputState(self));
    }

    [[nodiscard]] float getOutputLatency() const noexcept {
        return table->getOutputLatency(self);
    }

    [[nodiscard]] bool isOutputMuted() const noexcept {
        return table->isOutputMuted(self);
    }

    [[nodiscard]] bool isInterrupted() const noexcept {
        return table->isInterrupted(self);
    }

    void restartOutput() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->restartOutput(self, failure.getError());
        failure.check(code, kName, "restartOutput");
    }

    [[nodiscard]] TapClient openTap(const MixerClient::TapOptions& options) const {
        const HaylenAudioMixerTapOptions optionsValue = MixerClient::TapOptions::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->openTap(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "openTap");
        failure.requireWhole<TapClient>(result, kName, "openTap");
        return TapClient(result);
    }

  private:
    const HaylenAudioMixerTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::audio

namespace haylen::core {

template <> struct EnumNames<haylen::audio::MixerClient::PanningModel> : EnumTable<haylen::audio::MixerClient::PanningModel> {
    static constexpr std::array<Entry, 4> kNames{{{"inherit", Value::Inherit}, {"auto", Value::Auto}, {"speakers", Value::Speakers}, {"hrtf", Value::Hrtf}}};
};

template <> struct EnumNames<haylen::audio::MixerClient::OutputState> : EnumTable<haylen::audio::MixerClient::OutputState> {
    static constexpr std::array<Entry, 4> kNames{{{"running", Value::Running}, {"locked", Value::Locked}, {"suspended", Value::Suspended}, {"unavailable", Value::Unavailable}}};
};

template <> struct EnumNames<haylen::audio::MixerClient::Steal> : EnumTable<haylen::audio::MixerClient::Steal> {
    static constexpr std::array<Entry, 3> kNames{{{"oldest", Value::Oldest}, {"quietest", Value::Quietest}, {"none", Value::None}}};
};

template <> struct EnumNames<haylen::audio::MixerClient::BusSession> : EnumTable<haylen::audio::MixerClient::BusSession> {
    static constexpr std::array<Entry, 2> kNames{{{"hold", Value::Hold}, {"leave", Value::Leave}}};
};

template <> struct EnumNames<haylen::audio::MixerClient::ZoneShape> : EnumTable<haylen::audio::MixerClient::ZoneShape> {
    static constexpr std::array<Entry, 2> kNames{{{"box", Value::Box}, {"sphere", Value::Sphere}}};
};

template <> struct EnumNames<haylen::audio::MixerClient::Speaker> : EnumTable<haylen::audio::MixerClient::Speaker> {
    static constexpr std::array<Entry, 11> kNames{{{"mono", Value::Mono}, {"frontLeft", Value::FrontLeft}, {"frontRight", Value::FrontRight}, {"frontCenter", Value::FrontCenter}, {"lowFrequency", Value::LowFrequency}, {"backLeft", Value::BackLeft}, {"backRight", Value::BackRight}, {"backCenter", Value::BackCenter}, {"sideLeft", Value::SideLeft}, {"sideRight", Value::SideRight}, {"other", Value::Other}}};
};

} // namespace haylen::core
