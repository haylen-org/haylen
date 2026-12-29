// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `29452844036085358f9d290ef52ce42a5b08544ecc257c8f4a862d3b7b5d2db5`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/audio/EffectClient.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/audio/SoundClient.hpp"
#include "haylen/audio/SoundStreamClient.hpp"
#include "haylen/audio/SpatializerClient.hpp"
#include "haylen/audio/TapClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/platform/AudioRouteClient.hpp"

namespace haylen::audio {

// The base of an implementation of `haylen.audio.Mixer`, whose object fills the table of the contract with the functions of the class.
class MixerProvider {
  public:
    virtual ~MixerProvider() = default;

    MixerProvider(const MixerProvider&) = delete;
    MixerProvider& operator=(const MixerProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] MixerClient getClient() noexcept {
        return MixerClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static MixerProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<MixerProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] MixerClient getInner() const noexcept {
        return MixerClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    [[nodiscard]] virtual HaylenHandle play(SoundClient sound, const MixerClient::PlayOptions& options) = 0;
    [[nodiscard]] virtual HaylenHandle playMusic(SoundClient sound, const MixerClient::MusicOptions& options) = 0;
    [[nodiscard]] virtual SoundClient getMusic() = 0;
    [[nodiscard]] virtual HaylenHandle playStream(SoundStreamClient stream, const MixerClient::PlayOptions& options) = 0;
    virtual void stopMusic(float fadeOut) = 0;
    virtual void stop(HaylenHandle voice, float fadeOut) = 0;
    virtual void stopAll(float fadeOut) = 0;
    virtual void pause(HaylenHandle voice) noexcept = 0;
    virtual void resume(HaylenHandle voice) noexcept = 0;
    [[nodiscard]] virtual bool isPaused(HaylenHandle voice) noexcept = 0;
    [[nodiscard]] virtual bool isActive(HaylenHandle voice) noexcept = 0;
    [[nodiscard]] virtual haylen::core::ProcessMode getProcessMode(HaylenHandle voice) noexcept = 0;
    virtual void setVolume(HaylenHandle voice, float volume) = 0;
    [[nodiscard]] virtual float getVolume(HaylenHandle voice) noexcept = 0;
    virtual void setPitch(HaylenHandle voice, float pitch) = 0;
    [[nodiscard]] virtual float getPitch(HaylenHandle voice) noexcept = 0;
    virtual void setPan(HaylenHandle voice, float pan) = 0;
    [[nodiscard]] virtual float getPan(HaylenHandle voice) noexcept = 0;
    virtual void setLowFrequencySend(HaylenHandle voice, float send) = 0;
    [[nodiscard]] virtual float getLowFrequencySend(HaylenHandle voice) noexcept = 0;
    virtual void setEmitter(HaylenHandle voice, const SpatializerClient::Emitter& emitter) = 0;
    [[nodiscard]] virtual SpatializerClient::Emitter getEmitter(HaylenHandle voice) = 0;
    virtual void setPanningModel(HaylenHandle voice, MixerClient::PanningModel model) noexcept = 0;
    [[nodiscard]] virtual MixerClient::PanningModel getPanningModel(HaylenHandle voice) noexcept = 0;
    [[nodiscard]] virtual SpatializerClient::SpatialMix getSpatialMix(HaylenHandle voice) = 0;
    virtual void setTime(HaylenHandle voice, float seconds) = 0;
    [[nodiscard]] virtual double getTime(HaylenHandle voice) noexcept = 0;
    virtual void addEffect(HaylenHandle voice, EffectClient effect) = 0;
    virtual void removeEffect(HaylenHandle voice, EffectClient effect) = 0;
    virtual void listEffects(HaylenHandle voice, HaylenSink effects) = 0;
    virtual void setOcclusion(HaylenHandle voice, const MixerClient::Occlusion& occlusion) = 0;
    [[nodiscard]] virtual MixerClient::Occlusion getOcclusion(HaylenHandle voice) noexcept = 0;
    virtual void setSend(HaylenHandle voice, HaylenHandle bus, float level) = 0;
    [[nodiscard]] virtual float getSend(HaylenHandle voice, HaylenHandle bus) = 0;
    virtual void setVoiceBus(HaylenHandle voice, HaylenHandle bus) = 0;
    [[nodiscard]] virtual HaylenHandle getVoiceBus(HaylenHandle voice) noexcept = 0;
    virtual HaylenHandle addZone(const MixerClient::Zone& zone, HaylenOwner owner) = 0;
    virtual void setZone(HaylenHandle zone, const MixerClient::Zone& value) = 0;
    [[nodiscard]] virtual MixerClient::Zone getZone(HaylenHandle zone) = 0;
    virtual void removeZone(HaylenHandle zone) = 0;
    virtual void setLimit(SoundClient sound, const MixerClient::Limit& limit) = 0;
    [[nodiscard]] virtual MixerClient::Limit getLimit(SoundClient sound) = 0;
    virtual void seedVariation(std::uint64_t seed) noexcept = 0;
    [[nodiscard]] virtual std::uint32_t getVoiceCount() noexcept = 0;
    [[nodiscard]] virtual bool isPlaying() noexcept = 0;
    virtual void pauseAll() noexcept = 0;
    virtual void resumeAll() noexcept = 0;
    virtual void setHoldingPlays(bool holding) noexcept = 0;
    [[nodiscard]] virtual bool isHoldingPlays() noexcept = 0;
    virtual HaylenHandle addBus(const MixerClient::BusOptions& options, HaylenOwner owner) = 0;
    virtual void removeBus(HaylenHandle bus) = 0;
    [[nodiscard]] virtual HaylenHandle findBus(std::string_view name) = 0;
    [[nodiscard]] virtual std::string_view getBusName(HaylenHandle bus) = 0;
    virtual void readBuses(HaylenSink buses) = 0;
    virtual void readEmitters(HaylenSink emitters) = 0;
    virtual void setBusVolume(HaylenHandle bus, float volume, float fadeSeconds) = 0;
    [[nodiscard]] virtual float getBusVolume(HaylenHandle bus) = 0;
    virtual void muteBus(HaylenHandle bus) = 0;
    virtual void unmuteBus(HaylenHandle bus) = 0;
    [[nodiscard]] virtual bool isBusMuted(HaylenHandle bus) = 0;
    virtual void setBusSession(HaylenHandle bus, MixerClient::BusSession session) = 0;
    [[nodiscard]] virtual MixerClient::BusSession getBusSession(HaylenHandle bus) = 0;
    [[nodiscard]] virtual bool isHoldingSession() noexcept = 0;
    virtual void setBusProcessMode(HaylenHandle bus, haylen::core::ProcessMode mode) = 0;
    [[nodiscard]] virtual haylen::core::ProcessMode getBusProcessMode(HaylenHandle bus) = 0;
    virtual void setBusPanningModel(HaylenHandle bus, MixerClient::PanningModel model) = 0;
    [[nodiscard]] virtual MixerClient::PanningModel getBusPanningModel(HaylenHandle bus) = 0;
    virtual void addBusEffect(HaylenHandle bus, EffectClient effect) = 0;
    virtual void removeBusEffect(HaylenHandle bus, EffectClient effect) = 0;
    virtual void listBusEffects(HaylenHandle bus, HaylenSink effects) = 0;
    virtual void setListener(const SpatializerClient::Listener& listener) = 0;
    [[nodiscard]] virtual SpatializerClient::Listener getListener() noexcept = 0;
    virtual void shiftOrigin(haylen::math::DVec3 offset) = 0;
    virtual void setSpatialization(SpatializerClient::Space space, const SpatializerClient::Spatialization& settings) = 0;
    [[nodiscard]] virtual SpatializerClient::Spatialization getSpatialization(SpatializerClient::Space space) noexcept = 0;
    virtual void setSpatializer(SpatializerClient spatializer, HaylenOwner owner) = 0;
    virtual void setHrtfSet(std::span<const std::byte> data) = 0;
    [[nodiscard]] virtual std::span<const std::byte> getHrtfSet() = 0;
    [[nodiscard]] virtual haylen::platform::AudioRouteClient::Headphones getHeadphones() noexcept = 0;
    [[nodiscard]] virtual MixerClient::Format getFormat() noexcept = 0;
    [[nodiscard]] virtual MixerClient::Speaker getSpeaker(std::uint32_t channel) = 0;
    [[nodiscard]] virtual bool hasDevice() noexcept = 0;
    [[nodiscard]] virtual bool isOutputAvailable() noexcept = 0;
    [[nodiscard]] virtual bool isOutputOpening() noexcept = 0;
    [[nodiscard]] virtual MixerClient::OutputState getOutputState() noexcept = 0;
    [[nodiscard]] virtual float getOutputLatency() noexcept = 0;
    [[nodiscard]] virtual bool isOutputMuted() noexcept = 0;
    [[nodiscard]] virtual bool isInterrupted() noexcept = 0;
    virtual void restartOutput() = 0;
    [[nodiscard]] virtual TapClient openTap(const MixerClient::TapOptions& options) = 0;

  protected:
    MixerProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult playEntry(void* self, HaylenObject sound, const HaylenAudioMixerPlayOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "play", {{options == nullptr ? nullptr : &options->header, HAYLEN_AUDIO_MIXER_PLAY_OPTIONS_TYPE, "haylen.audio.Mixer.PlayOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<MixerProvider*>(self)->getKnownChains(), MixerClient::kName, "play");
            haylen::core::ContractArguments::require(sound, MixerClient::kName, "play", "sound");
            for (const HaylenObject& item : std::span(options->effects, options->effectsCount)) {
                haylen::core::ContractArguments::require(item, MixerClient::kName, "play", "options.effects");
            }
            *result = static_cast<MixerProvider*>(self)->play(SoundClient(sound), MixerClient::PlayOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult playMusicEntry(void* self, HaylenObject sound, const HaylenAudioMixerMusicOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "playMusic", {{options == nullptr ? nullptr : &options->header, HAYLEN_AUDIO_MIXER_MUSIC_OPTIONS_TYPE, "haylen.audio.Mixer.MusicOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<MixerProvider*>(self)->getKnownChains(), MixerClient::kName, "playMusic");
            haylen::core::ContractArguments::require(sound, MixerClient::kName, "playMusic", "sound");
            *result = static_cast<MixerProvider*>(self)->playMusic(SoundClient(sound), MixerClient::MusicOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult getMusicEntry(void* self, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "getMusic", {}}, [&] { *result = static_cast<MixerProvider*>(self)->getMusic().getObject(); });
    }

    static HaylenResult playStreamEntry(void* self, HaylenObject stream, const HaylenAudioMixerPlayOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "playStream", {{options == nullptr ? nullptr : &options->header, HAYLEN_AUDIO_MIXER_PLAY_OPTIONS_TYPE, "haylen.audio.Mixer.PlayOptions"}}}, [&]() noexcept {
            haylen::core::ContractArguments::release<SoundStreamClient>(stream);
            if (options != nullptr && options->header.type == HAYLEN_AUDIO_MIXER_PLAY_OPTIONS_TYPE) {
                static_cast<MixerProvider*>(self)->releaseChain(options->header.next);
            }
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<MixerProvider*>(self)->getKnownChains(), MixerClient::kName, "playStream");
            haylen::core::ContractArguments::requireWhole<SoundStreamClient>(stream, MixerClient::kName, "playStream", "stream");
            for (const HaylenObject& item : std::span(options->effects, options->effectsCount)) {
                haylen::core::ContractArguments::require(item, MixerClient::kName, "playStream", "options.effects");
            }
            const auto optionsValue = MixerClient::PlayOptions::fromC(*options);
            handed.pass();
            *result = static_cast<MixerProvider*>(self)->playStream(SoundStreamClient(stream), optionsValue);
        });
        // clang-format on
    }

    static HaylenResult stopMusicEntry(void* self, float fadeOut, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "stopMusic", {}}, [&] { static_cast<MixerProvider*>(self)->stopMusic(fadeOut); });
    }

    static HaylenResult stopEntry(void* self, HaylenHandle voice, float fadeOut, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "stop", {}}, [&] { static_cast<MixerProvider*>(self)->stop(voice, fadeOut); });
    }

    static HaylenResult stopAllEntry(void* self, float fadeOut, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "stopAll", {}}, [&] { static_cast<MixerProvider*>(self)->stopAll(fadeOut); });
    }

    static void pauseEntry(void* self, HaylenHandle voice) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "pause", {}}, [&]() noexcept { static_cast<MixerProvider*>(self)->pause(voice); });
    }

    static void resumeEntry(void* self, HaylenHandle voice) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "resume", {}}, [&]() noexcept { static_cast<MixerProvider*>(self)->resume(voice); });
    }

    static bool isPausedEntry(void* self, HaylenHandle voice) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "isPaused", {}}, [&]() noexcept { return static_cast<MixerProvider*>(self)->isPaused(voice); });
    }

    static bool isActiveEntry(void* self, HaylenHandle voice) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "isActive", {}}, [&]() noexcept { return static_cast<MixerProvider*>(self)->isActive(voice); });
    }

    static uint32_t getProcessModeEntry(void* self, HaylenHandle voice) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "getProcessMode", {}}, [&]() noexcept { return static_cast<std::uint32_t>(static_cast<MixerProvider*>(self)->getProcessMode(voice)); });
    }

    static HaylenResult setVolumeEntry(void* self, HaylenHandle voice, float volume, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "setVolume", {}}, [&] { static_cast<MixerProvider*>(self)->setVolume(voice, volume); });
    }

    static float getVolumeEntry(void* self, HaylenHandle voice) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "getVolume", {}}, [&]() noexcept { return static_cast<MixerProvider*>(self)->getVolume(voice); });
    }

    static HaylenResult setPitchEntry(void* self, HaylenHandle voice, float pitch, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "setPitch", {}}, [&] { static_cast<MixerProvider*>(self)->setPitch(voice, pitch); });
    }

    static float getPitchEntry(void* self, HaylenHandle voice) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "getPitch", {}}, [&]() noexcept { return static_cast<MixerProvider*>(self)->getPitch(voice); });
    }

    static HaylenResult setPanEntry(void* self, HaylenHandle voice, float pan, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "setPan", {}}, [&] { static_cast<MixerProvider*>(self)->setPan(voice, pan); });
    }

    static float getPanEntry(void* self, HaylenHandle voice) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "getPan", {}}, [&]() noexcept { return static_cast<MixerProvider*>(self)->getPan(voice); });
    }

    static HaylenResult setLowFrequencySendEntry(void* self, HaylenHandle voice, float send, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "setLowFrequencySend", {}}, [&] { static_cast<MixerProvider*>(self)->setLowFrequencySend(voice, send); });
    }

    static float getLowFrequencySendEntry(void* self, HaylenHandle voice) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "getLowFrequencySend", {}}, [&]() noexcept { return static_cast<MixerProvider*>(self)->getLowFrequencySend(voice); });
    }

    static HaylenResult setEmitterEntry(void* self, HaylenHandle voice, const HaylenAudioSpatializerEmitter* emitter, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "setEmitter", {{emitter == nullptr ? nullptr : &emitter->header, HAYLEN_AUDIO_SPATIALIZER_EMITTER_TYPE, "haylen.audio.Spatializer.Emitter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(emitter->header.next, static_cast<MixerProvider*>(self)->getKnownChains(), MixerClient::kName, "setEmitter");
            static_cast<MixerProvider*>(self)->setEmitter(voice, SpatializerClient::Emitter::fromC(*emitter));
        });
        // clang-format on
    }

    static HaylenResult getEmitterEntry(void* self, HaylenHandle voice, HaylenAudioSpatializerEmitter* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "getEmitter", {}}, [&] { *result = SpatializerClient::Emitter::toC(static_cast<MixerProvider*>(self)->getEmitter(voice)); });
    }

    static void setPanningModelEntry(void* self, HaylenHandle voice, uint32_t model) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "setPanningModel", {}}, [&]() noexcept { static_cast<MixerProvider*>(self)->setPanningModel(voice, static_cast<MixerClient::PanningModel>(model)); });
    }

    static uint32_t getPanningModelEntry(void* self, HaylenHandle voice) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "getPanningModel", {}}, [&]() noexcept { return static_cast<std::uint32_t>(static_cast<MixerProvider*>(self)->getPanningModel(voice)); });
    }

    static HaylenResult getSpatialMixEntry(void* self, HaylenHandle voice, HaylenAudioSpatializerSpatialMix* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "getSpatialMix", {}}, [&] { *result = SpatializerClient::SpatialMix::toC(static_cast<MixerProvider*>(self)->getSpatialMix(voice)); });
    }

    static HaylenResult setTimeEntry(void* self, HaylenHandle voice, float seconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "setTime", {}}, [&] { static_cast<MixerProvider*>(self)->setTime(voice, seconds); });
    }

    static double getTimeEntry(void* self, HaylenHandle voice) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "getTime", {}}, [&]() noexcept { return static_cast<MixerProvider*>(self)->getTime(voice); });
    }

    static HaylenResult addEffectEntry(void* self, HaylenHandle voice, HaylenObject effect, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "addEffect", {}}, [&] {
            haylen::core::ContractArguments::require(effect, MixerClient::kName, "addEffect", "effect");
            static_cast<MixerProvider*>(self)->addEffect(voice, EffectClient(effect));
        });
        // clang-format on
    }

    static HaylenResult removeEffectEntry(void* self, HaylenHandle voice, HaylenObject effect, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "removeEffect", {}}, [&] {
            haylen::core::ContractArguments::require(effect, MixerClient::kName, "removeEffect", "effect");
            static_cast<MixerProvider*>(self)->removeEffect(voice, EffectClient(effect));
        });
        // clang-format on
    }

    static HaylenResult listEffectsEntry(void* self, HaylenHandle voice, HaylenSink effects, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "listEffects", {}}, [&] { static_cast<MixerProvider*>(self)->listEffects(voice, effects); });
    }

    static HaylenResult setOcclusionEntry(void* self, HaylenHandle voice, const HaylenAudioMixerOcclusion* occlusion, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "setOcclusion", {{occlusion == nullptr ? nullptr : &occlusion->header, HAYLEN_AUDIO_MIXER_OCCLUSION_TYPE, "haylen.audio.Mixer.Occlusion"}}}, [&] {
            haylen::core::ContractChain::requireKnown(occlusion->header.next, static_cast<MixerProvider*>(self)->getKnownChains(), MixerClient::kName, "setOcclusion");
            static_cast<MixerProvider*>(self)->setOcclusion(voice, MixerClient::Occlusion::fromC(*occlusion));
        });
        // clang-format on
    }

    static void getOcclusionEntry(void* self, HaylenHandle voice, HaylenAudioMixerOcclusion* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "getOcclusion", {}}, [&]() noexcept { *result = MixerClient::Occlusion::toC(static_cast<MixerProvider*>(self)->getOcclusion(voice)); });
    }

    static HaylenResult setSendEntry(void* self, HaylenHandle voice, HaylenHandle bus, float level, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "setSend", {}}, [&] { static_cast<MixerProvider*>(self)->setSend(voice, bus, level); });
    }

    static HaylenResult getSendEntry(void* self, HaylenHandle voice, HaylenHandle bus, float* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "getSend", {}}, [&] { *result = static_cast<MixerProvider*>(self)->getSend(voice, bus); });
    }

    static HaylenResult setVoiceBusEntry(void* self, HaylenHandle voice, HaylenHandle bus, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "setVoiceBus", {}}, [&] { static_cast<MixerProvider*>(self)->setVoiceBus(voice, bus); });
    }

    static HaylenHandle getVoiceBusEntry(void* self, HaylenHandle voice) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "getVoiceBus", {}}, [&]() noexcept { return static_cast<MixerProvider*>(self)->getVoiceBus(voice); });
    }

    static HaylenResult addZoneEntry(void* self, const HaylenAudioMixerZone* zone, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "addZone", {{zone == nullptr ? nullptr : &zone->header, HAYLEN_AUDIO_MIXER_ZONE_TYPE, "haylen.audio.Mixer.Zone"}}}, [&] {
            haylen::core::ContractChain::requireKnown(zone->header.next, static_cast<MixerProvider*>(self)->getKnownChains(), MixerClient::kName, "addZone");
            haylen::core::ContractArguments::requireOwner(owner, MixerClient::kName, "addZone", "owner");
            *result = static_cast<MixerProvider*>(self)->addZone(MixerClient::Zone::fromC(*zone), owner);
        });
        // clang-format on
    }

    static HaylenResult setZoneEntry(void* self, HaylenHandle zone, const HaylenAudioMixerZone* value, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "setZone", {{value == nullptr ? nullptr : &value->header, HAYLEN_AUDIO_MIXER_ZONE_TYPE, "haylen.audio.Mixer.Zone"}}}, [&] {
            haylen::core::ContractChain::requireKnown(value->header.next, static_cast<MixerProvider*>(self)->getKnownChains(), MixerClient::kName, "setZone");
            static_cast<MixerProvider*>(self)->setZone(zone, MixerClient::Zone::fromC(*value));
        });
        // clang-format on
    }

    static HaylenResult getZoneEntry(void* self, HaylenHandle zone, HaylenAudioMixerZone* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "getZone", {}}, [&] { *result = MixerClient::Zone::toC(static_cast<MixerProvider*>(self)->getZone(zone)); });
    }

    static HaylenResult removeZoneEntry(void* self, HaylenHandle zone, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "removeZone", {}}, [&] { static_cast<MixerProvider*>(self)->removeZone(zone); });
    }

    static HaylenResult setLimitEntry(void* self, HaylenObject sound, const HaylenAudioMixerLimit* limit, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "setLimit", {{limit == nullptr ? nullptr : &limit->header, HAYLEN_AUDIO_MIXER_LIMIT_TYPE, "haylen.audio.Mixer.Limit"}}}, [&] {
            haylen::core::ContractChain::requireKnown(limit->header.next, static_cast<MixerProvider*>(self)->getKnownChains(), MixerClient::kName, "setLimit");
            haylen::core::ContractArguments::require(sound, MixerClient::kName, "setLimit", "sound");
            static_cast<MixerProvider*>(self)->setLimit(SoundClient(sound), MixerClient::Limit::fromC(*limit));
        });
        // clang-format on
    }

    static HaylenResult getLimitEntry(void* self, HaylenObject sound, HaylenAudioMixerLimit* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "getLimit", {}}, [&] {
            haylen::core::ContractArguments::require(sound, MixerClient::kName, "getLimit", "sound");
            *result = MixerClient::Limit::toC(static_cast<MixerProvider*>(self)->getLimit(SoundClient(sound)));
        });
        // clang-format on
    }

    static void seedVariationEntry(void* self, uint64_t seed) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "seedVariation", {}}, [&]() noexcept { static_cast<MixerProvider*>(self)->seedVariation(seed); });
    }

    static uint32_t getVoiceCountEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "getVoiceCount", {}}, [&]() noexcept { return static_cast<MixerProvider*>(self)->getVoiceCount(); });
    }

    static bool isPlayingEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "isPlaying", {}}, [&]() noexcept { return static_cast<MixerProvider*>(self)->isPlaying(); });
    }

    static void pauseAllEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "pauseAll", {}}, [&]() noexcept { static_cast<MixerProvider*>(self)->pauseAll(); });
    }

    static void resumeAllEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "resumeAll", {}}, [&]() noexcept { static_cast<MixerProvider*>(self)->resumeAll(); });
    }

    static void setHoldingPlaysEntry(void* self, bool holding) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "setHoldingPlays", {}}, [&]() noexcept { static_cast<MixerProvider*>(self)->setHoldingPlays(holding); });
    }

    static bool isHoldingPlaysEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "isHoldingPlays", {}}, [&]() noexcept { return static_cast<MixerProvider*>(self)->isHoldingPlays(); });
    }

    static HaylenResult addBusEntry(void* self, const HaylenAudioMixerBusOptions* options, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "addBus", {{options == nullptr ? nullptr : &options->header, HAYLEN_AUDIO_MIXER_BUS_OPTIONS_TYPE, "haylen.audio.Mixer.BusOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<MixerProvider*>(self)->getKnownChains(), MixerClient::kName, "addBus");
            haylen::core::ContractArguments::requireOwner(owner, MixerClient::kName, "addBus", "owner");
            *result = static_cast<MixerProvider*>(self)->addBus(MixerClient::BusOptions::fromC(*options), owner);
        });
        // clang-format on
    }

    static HaylenResult removeBusEntry(void* self, HaylenHandle bus, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "removeBus", {}}, [&] { static_cast<MixerProvider*>(self)->removeBus(bus); });
    }

    static HaylenResult findBusEntry(void* self, HaylenString name, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "findBus", {}}, [&] { *result = static_cast<MixerProvider*>(self)->findBus(haylen::core::ContractValues::fromC(name)); });
    }

    static HaylenResult getBusNameEntry(void* self, HaylenHandle bus, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "getBusName", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<MixerProvider*>(self)->getBusName(bus)); });
    }

    static HaylenResult readBusesEntry(void* self, HaylenSink buses, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "readBuses", {}}, [&] { static_cast<MixerProvider*>(self)->readBuses(buses); });
    }

    static HaylenResult readEmittersEntry(void* self, HaylenSink emitters, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "readEmitters", {}}, [&] { static_cast<MixerProvider*>(self)->readEmitters(emitters); });
    }

    static HaylenResult setBusVolumeEntry(void* self, HaylenHandle bus, float volume, float fadeSeconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "setBusVolume", {}}, [&] { static_cast<MixerProvider*>(self)->setBusVolume(bus, volume, fadeSeconds); });
    }

    static HaylenResult getBusVolumeEntry(void* self, HaylenHandle bus, float* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "getBusVolume", {}}, [&] { *result = static_cast<MixerProvider*>(self)->getBusVolume(bus); });
    }

    static HaylenResult muteBusEntry(void* self, HaylenHandle bus, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "muteBus", {}}, [&] { static_cast<MixerProvider*>(self)->muteBus(bus); });
    }

    static HaylenResult unmuteBusEntry(void* self, HaylenHandle bus, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "unmuteBus", {}}, [&] { static_cast<MixerProvider*>(self)->unmuteBus(bus); });
    }

    static HaylenResult isBusMutedEntry(void* self, HaylenHandle bus, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "isBusMuted", {}}, [&] { *result = static_cast<MixerProvider*>(self)->isBusMuted(bus); });
    }

    static HaylenResult setBusSessionEntry(void* self, HaylenHandle bus, uint32_t session, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "setBusSession", {}}, [&] { static_cast<MixerProvider*>(self)->setBusSession(bus, static_cast<MixerClient::BusSession>(session)); });
    }

    static HaylenResult getBusSessionEntry(void* self, HaylenHandle bus, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "getBusSession", {}}, [&] { *result = static_cast<std::uint32_t>(static_cast<MixerProvider*>(self)->getBusSession(bus)); });
    }

    static bool isHoldingSessionEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "isHoldingSession", {}}, [&]() noexcept { return static_cast<MixerProvider*>(self)->isHoldingSession(); });
    }

    static HaylenResult setBusProcessModeEntry(void* self, HaylenHandle bus, uint32_t mode, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "setBusProcessMode", {}}, [&] { static_cast<MixerProvider*>(self)->setBusProcessMode(bus, static_cast<haylen::core::ProcessMode>(mode)); });
    }

    static HaylenResult getBusProcessModeEntry(void* self, HaylenHandle bus, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "getBusProcessMode", {}}, [&] { *result = static_cast<std::uint32_t>(static_cast<MixerProvider*>(self)->getBusProcessMode(bus)); });
    }

    static HaylenResult setBusPanningModelEntry(void* self, HaylenHandle bus, uint32_t model, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "setBusPanningModel", {}}, [&] { static_cast<MixerProvider*>(self)->setBusPanningModel(bus, static_cast<MixerClient::PanningModel>(model)); });
    }

    static HaylenResult getBusPanningModelEntry(void* self, HaylenHandle bus, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "getBusPanningModel", {}}, [&] { *result = static_cast<std::uint32_t>(static_cast<MixerProvider*>(self)->getBusPanningModel(bus)); });
    }

    static HaylenResult addBusEffectEntry(void* self, HaylenHandle bus, HaylenObject effect, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "addBusEffect", {}}, [&] {
            haylen::core::ContractArguments::require(effect, MixerClient::kName, "addBusEffect", "effect");
            static_cast<MixerProvider*>(self)->addBusEffect(bus, EffectClient(effect));
        });
        // clang-format on
    }

    static HaylenResult removeBusEffectEntry(void* self, HaylenHandle bus, HaylenObject effect, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "removeBusEffect", {}}, [&] {
            haylen::core::ContractArguments::require(effect, MixerClient::kName, "removeBusEffect", "effect");
            static_cast<MixerProvider*>(self)->removeBusEffect(bus, EffectClient(effect));
        });
        // clang-format on
    }

    static HaylenResult listBusEffectsEntry(void* self, HaylenHandle bus, HaylenSink effects, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "listBusEffects", {}}, [&] { static_cast<MixerProvider*>(self)->listBusEffects(bus, effects); });
    }

    static HaylenResult setListenerEntry(void* self, const HaylenAudioSpatializerListener* listener, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "setListener", {{listener == nullptr ? nullptr : &listener->header, HAYLEN_AUDIO_SPATIALIZER_LISTENER_TYPE, "haylen.audio.Spatializer.Listener"}}}, [&] {
            haylen::core::ContractChain::requireKnown(listener->header.next, static_cast<MixerProvider*>(self)->getKnownChains(), MixerClient::kName, "setListener");
            static_cast<MixerProvider*>(self)->setListener(SpatializerClient::Listener::fromC(*listener));
        });
        // clang-format on
    }

    static void getListenerEntry(void* self, HaylenAudioSpatializerListener* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "getListener", {}}, [&]() noexcept { *result = SpatializerClient::Listener::toC(static_cast<MixerProvider*>(self)->getListener()); });
    }

    static HaylenResult shiftOriginEntry(void* self, HaylenDVec3 offset, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "shiftOrigin", {}}, [&] { static_cast<MixerProvider*>(self)->shiftOrigin(haylen::core::ContractValues::fromC(offset)); });
    }

    static HaylenResult setSpatializationEntry(void* self, uint32_t space, const HaylenAudioSpatializerSpatialization* settings, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "setSpatialization", {{settings == nullptr ? nullptr : &settings->header, HAYLEN_AUDIO_SPATIALIZER_SPATIALIZATION_TYPE, "haylen.audio.Spatializer.Spatialization"}}}, [&] {
            haylen::core::ContractChain::requireKnown(settings->header.next, static_cast<MixerProvider*>(self)->getKnownChains(), MixerClient::kName, "setSpatialization");
            static_cast<MixerProvider*>(self)->setSpatialization(static_cast<SpatializerClient::Space>(space), SpatializerClient::Spatialization::fromC(*settings));
        });
        // clang-format on
    }

    static void getSpatializationEntry(void* self, uint32_t space, HaylenAudioSpatializerSpatialization* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "getSpatialization", {}}, [&]() noexcept { *result = SpatializerClient::Spatialization::toC(static_cast<MixerProvider*>(self)->getSpatialization(static_cast<SpatializerClient::Space>(space))); });
    }

    static HaylenResult setSpatializerEntry(void* self, HaylenObject spatializer, HaylenOwner owner, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "setSpatializer", {}}, [&] {
            haylen::core::ContractArguments::require(spatializer, MixerClient::kName, "setSpatializer", "spatializer");
            static_cast<MixerProvider*>(self)->setSpatializer(SpatializerClient(spatializer), owner);
        });
        // clang-format on
    }

    static HaylenResult setHrtfSetEntry(void* self, HaylenBytes data, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "setHrtfSet", {}}, [&] { static_cast<MixerProvider*>(self)->setHrtfSet(haylen::core::ContractValues::fromC(data)); });
    }

    static HaylenResult getHrtfSetEntry(void* self, HaylenBytes* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "getHrtfSet", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<MixerProvider*>(self)->getHrtfSet()); });
    }

    static uint32_t getHeadphonesEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "getHeadphones", {}}, [&]() noexcept { return static_cast<std::uint32_t>(static_cast<MixerProvider*>(self)->getHeadphones()); });
    }

    static void getFormatEntry(void* self, HaylenAudioMixerFormat* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = MixerClient::Format::toC(static_cast<MixerProvider*>(self)->getFormat()); });
    }

    static HaylenResult getSpeakerEntry(void* self, uint32_t channel, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "getSpeaker", {}}, [&] { *result = static_cast<std::uint32_t>(static_cast<MixerProvider*>(self)->getSpeaker(channel)); });
    }

    static bool hasDeviceEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "hasDevice", {}}, [&]() noexcept { return static_cast<MixerProvider*>(self)->hasDevice(); });
    }

    static bool isOutputAvailableEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "isOutputAvailable", {}}, [&]() noexcept { return static_cast<MixerProvider*>(self)->isOutputAvailable(); });
    }

    static bool isOutputOpeningEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "isOutputOpening", {}}, [&]() noexcept { return static_cast<MixerProvider*>(self)->isOutputOpening(); });
    }

    static uint32_t getOutputStateEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "getOutputState", {}}, [&]() noexcept { return static_cast<std::uint32_t>(static_cast<MixerProvider*>(self)->getOutputState()); });
    }

    static float getOutputLatencyEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "getOutputLatency", {}}, [&]() noexcept { return static_cast<MixerProvider*>(self)->getOutputLatency(); });
    }

    static bool isOutputMutedEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "isOutputMuted", {}}, [&]() noexcept { return static_cast<MixerProvider*>(self)->isOutputMuted(); });
    }

    static bool isInterruptedEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "isInterrupted", {}}, [&]() noexcept { return static_cast<MixerProvider*>(self)->isInterrupted(); });
    }

    static HaylenResult restartOutputEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "restartOutput", {}}, [&] { static_cast<MixerProvider*>(self)->restartOutput(); });
    }

    static HaylenResult openTapEntry(void* self, const HaylenAudioMixerTapOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MixerClient::kName, "openTap", {{options == nullptr ? nullptr : &options->header, HAYLEN_AUDIO_MIXER_TAP_OPTIONS_TYPE, "haylen.audio.Mixer.TapOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<MixerProvider*>(self)->getKnownChains(), MixerClient::kName, "openTap");
            *result = static_cast<MixerProvider*>(self)->openTap(MixerClient::TapOptions::fromC(*options)).getObject();
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenAudioMixerTable& getTable() noexcept {
        static constexpr HaylenAudioMixerTable table{.play = &MixerProvider::playEntry, .playMusic = &MixerProvider::playMusicEntry, .getMusic = &MixerProvider::getMusicEntry, .playStream = &MixerProvider::playStreamEntry, .stopMusic = &MixerProvider::stopMusicEntry, .stop = &MixerProvider::stopEntry, .stopAll = &MixerProvider::stopAllEntry, .pause = &MixerProvider::pauseEntry, .resume = &MixerProvider::resumeEntry, .isPaused = &MixerProvider::isPausedEntry, .isActive = &MixerProvider::isActiveEntry, .getProcessMode = &MixerProvider::getProcessModeEntry, .setVolume = &MixerProvider::setVolumeEntry, .getVolume = &MixerProvider::getVolumeEntry, .setPitch = &MixerProvider::setPitchEntry, .getPitch = &MixerProvider::getPitchEntry, .setPan = &MixerProvider::setPanEntry, .getPan = &MixerProvider::getPanEntry, .setLowFrequencySend = &MixerProvider::setLowFrequencySendEntry, .getLowFrequencySend = &MixerProvider::getLowFrequencySendEntry, .setEmitter = &MixerProvider::setEmitterEntry, .getEmitter = &MixerProvider::getEmitterEntry, .setPanningModel = &MixerProvider::setPanningModelEntry, .getPanningModel = &MixerProvider::getPanningModelEntry, .getSpatialMix = &MixerProvider::getSpatialMixEntry, .setTime = &MixerProvider::setTimeEntry, .getTime = &MixerProvider::getTimeEntry, .addEffect = &MixerProvider::addEffectEntry, .removeEffect = &MixerProvider::removeEffectEntry, .listEffects = &MixerProvider::listEffectsEntry, .setOcclusion = &MixerProvider::setOcclusionEntry, .getOcclusion = &MixerProvider::getOcclusionEntry, .setSend = &MixerProvider::setSendEntry, .getSend = &MixerProvider::getSendEntry, .setVoiceBus = &MixerProvider::setVoiceBusEntry, .getVoiceBus = &MixerProvider::getVoiceBusEntry, .addZone = &MixerProvider::addZoneEntry, .setZone = &MixerProvider::setZoneEntry, .getZone = &MixerProvider::getZoneEntry, .removeZone = &MixerProvider::removeZoneEntry, .setLimit = &MixerProvider::setLimitEntry, .getLimit = &MixerProvider::getLimitEntry, .seedVariation = &MixerProvider::seedVariationEntry, .getVoiceCount = &MixerProvider::getVoiceCountEntry, .isPlaying = &MixerProvider::isPlayingEntry, .pauseAll = &MixerProvider::pauseAllEntry, .resumeAll = &MixerProvider::resumeAllEntry, .setHoldingPlays = &MixerProvider::setHoldingPlaysEntry, .isHoldingPlays = &MixerProvider::isHoldingPlaysEntry, .addBus = &MixerProvider::addBusEntry, .removeBus = &MixerProvider::removeBusEntry, .findBus = &MixerProvider::findBusEntry, .getBusName = &MixerProvider::getBusNameEntry, .readBuses = &MixerProvider::readBusesEntry, .readEmitters = &MixerProvider::readEmittersEntry, .setBusVolume = &MixerProvider::setBusVolumeEntry, .getBusVolume = &MixerProvider::getBusVolumeEntry, .muteBus = &MixerProvider::muteBusEntry, .unmuteBus = &MixerProvider::unmuteBusEntry, .isBusMuted = &MixerProvider::isBusMutedEntry, .setBusSession = &MixerProvider::setBusSessionEntry, .getBusSession = &MixerProvider::getBusSessionEntry, .isHoldingSession = &MixerProvider::isHoldingSessionEntry, .setBusProcessMode = &MixerProvider::setBusProcessModeEntry, .getBusProcessMode = &MixerProvider::getBusProcessModeEntry, .setBusPanningModel = &MixerProvider::setBusPanningModelEntry, .getBusPanningModel = &MixerProvider::getBusPanningModelEntry, .addBusEffect = &MixerProvider::addBusEffectEntry, .removeBusEffect = &MixerProvider::removeBusEffectEntry, .listBusEffects = &MixerProvider::listBusEffectsEntry, .setListener = &MixerProvider::setListenerEntry, .getListener = &MixerProvider::getListenerEntry, .shiftOrigin = &MixerProvider::shiftOriginEntry, .setSpatialization = &MixerProvider::setSpatializationEntry, .getSpatialization = &MixerProvider::getSpatializationEntry, .setSpatializer = &MixerProvider::setSpatializerEntry, .setHrtfSet = &MixerProvider::setHrtfSetEntry, .getHrtfSet = &MixerProvider::getHrtfSetEntry, .getHeadphones = &MixerProvider::getHeadphonesEntry, .getFormat = &MixerProvider::getFormatEntry, .getSpeaker = &MixerProvider::getSpeakerEntry, .hasDevice = &MixerProvider::hasDeviceEntry, .isOutputAvailable = &MixerProvider::isOutputAvailableEntry, .isOutputOpening = &MixerProvider::isOutputOpeningEntry, .getOutputState = &MixerProvider::getOutputStateEntry, .getOutputLatency = &MixerProvider::getOutputLatencyEntry, .isOutputMuted = &MixerProvider::isOutputMutedEntry, .isInterrupted = &MixerProvider::isInterruptedEntry, .restartOutput = &MixerProvider::restartOutputEntry, .openTap = &MixerProvider::openTapEntry};
        return table;
    }
};

} // namespace haylen::audio
