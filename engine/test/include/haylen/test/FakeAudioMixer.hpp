// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `f70abdb50ea9fed11910ff184ccb698f6713b23494e894a00d8e6050dfc08dd6`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/audio/MixerProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.audio.Mixer`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAudioMixer final : public haylen::audio::MixerProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::audio::SoundClient sound, const haylen::audio::MixerClient::PlayOptions& options)> play;
        std::function<HaylenHandle(haylen::audio::SoundClient sound, const haylen::audio::MixerClient::MusicOptions& options)> playMusic;
        std::function<haylen::audio::SoundClient()> getMusic;
        std::function<HaylenHandle(haylen::audio::SoundStreamClient stream, const haylen::audio::MixerClient::PlayOptions& options)> playStream;
        std::function<void(float fadeOut)> stopMusic;
        std::function<void(HaylenHandle voice, float fadeOut)> stop;
        std::function<void(float fadeOut)> stopAll;
        std::function<void(HaylenHandle voice)> pause;
        std::function<void(HaylenHandle voice)> resume;
        std::function<bool(HaylenHandle voice)> isPaused;
        std::function<bool(HaylenHandle voice)> isActive;
        std::function<haylen::core::ProcessMode(HaylenHandle voice)> getProcessMode;
        std::function<void(HaylenHandle voice, float volume)> setVolume;
        std::function<float(HaylenHandle voice)> getVolume;
        std::function<void(HaylenHandle voice, float pitch)> setPitch;
        std::function<float(HaylenHandle voice)> getPitch;
        std::function<void(HaylenHandle voice, float pan)> setPan;
        std::function<float(HaylenHandle voice)> getPan;
        std::function<void(HaylenHandle voice, float send)> setLowFrequencySend;
        std::function<float(HaylenHandle voice)> getLowFrequencySend;
        std::function<void(HaylenHandle voice, const haylen::audio::SpatializerClient::Emitter& emitter)> setEmitter;
        std::function<haylen::audio::SpatializerClient::Emitter(HaylenHandle voice)> getEmitter;
        std::function<void(HaylenHandle voice, haylen::audio::MixerClient::PanningModel model)> setPanningModel;
        std::function<haylen::audio::MixerClient::PanningModel(HaylenHandle voice)> getPanningModel;
        std::function<haylen::audio::SpatializerClient::SpatialMix(HaylenHandle voice)> getSpatialMix;
        std::function<void(HaylenHandle voice, float seconds)> setCursor;
        std::function<float(HaylenHandle voice)> getCursor;
        std::function<void(HaylenHandle voice, haylen::audio::EffectClient effect)> addEffect;
        std::function<void(HaylenHandle voice, haylen::audio::EffectClient effect)> removeEffect;
        std::function<void(HaylenHandle voice, HaylenSink effects)> listEffects;
        std::function<void(HaylenHandle voice, const haylen::audio::MixerClient::Occlusion& occlusion)> setOcclusion;
        std::function<haylen::audio::MixerClient::Occlusion(HaylenHandle voice)> getOcclusion;
        std::function<void(HaylenHandle voice, HaylenHandle bus, float level)> setSend;
        std::function<float(HaylenHandle voice, HaylenHandle bus)> getSend;
        std::function<void(HaylenHandle voice, HaylenHandle bus)> setVoiceBus;
        std::function<HaylenHandle(HaylenHandle voice)> getVoiceBus;
        std::function<HaylenHandle(const haylen::audio::MixerClient::Zone& zone, HaylenOwner owner)> addZone;
        std::function<void(HaylenHandle zone, const haylen::audio::MixerClient::Zone& value)> setZone;
        std::function<haylen::audio::MixerClient::Zone(HaylenHandle zone)> getZone;
        std::function<void(HaylenHandle zone)> removeZone;
        std::function<void(haylen::audio::SoundClient sound, const haylen::audio::MixerClient::Limit& limit)> setLimit;
        std::function<haylen::audio::MixerClient::Limit(haylen::audio::SoundClient sound)> getLimit;
        std::function<void(std::uint64_t seed)> seedVariation;
        std::function<std::uint32_t()> getVoiceCount;
        std::function<bool()> isPlaying;
        std::function<void()> pauseAll;
        std::function<void()> resumeAll;
        std::function<void(bool holding)> setHoldingPlays;
        std::function<bool()> isHoldingPlays;
        std::function<HaylenHandle(const haylen::audio::MixerClient::BusOptions& options, HaylenOwner owner)> addBus;
        std::function<void(HaylenHandle bus)> removeBus;
        std::function<HaylenHandle(std::string_view name)> findBus;
        std::function<std::string_view(HaylenHandle bus)> getBusName;
        std::function<void(HaylenSink buses)> readBuses;
        std::function<void(HaylenSink emitters)> readEmitters;
        std::function<void(HaylenHandle bus, float volume, float fadeSeconds)> setBusVolume;
        std::function<float(HaylenHandle bus)> getBusVolume;
        std::function<void(HaylenHandle bus)> muteBus;
        std::function<void(HaylenHandle bus)> unmuteBus;
        std::function<bool(HaylenHandle bus)> isBusMuted;
        std::function<void(HaylenHandle bus, haylen::audio::MixerClient::BusSession session)> setBusSession;
        std::function<haylen::audio::MixerClient::BusSession(HaylenHandle bus)> getBusSession;
        std::function<bool()> isHoldingSession;
        std::function<void(HaylenHandle bus, haylen::core::ProcessMode mode)> setBusProcessMode;
        std::function<haylen::core::ProcessMode(HaylenHandle bus)> getBusProcessMode;
        std::function<void(HaylenHandle bus, haylen::audio::MixerClient::PanningModel model)> setBusPanningModel;
        std::function<haylen::audio::MixerClient::PanningModel(HaylenHandle bus)> getBusPanningModel;
        std::function<void(HaylenHandle bus, haylen::audio::EffectClient effect)> addBusEffect;
        std::function<void(HaylenHandle bus, haylen::audio::EffectClient effect)> removeBusEffect;
        std::function<void(HaylenHandle bus, HaylenSink effects)> listBusEffects;
        std::function<void(const haylen::audio::SpatializerClient::Listener& listener)> setListener;
        std::function<haylen::audio::SpatializerClient::Listener()> getListener;
        std::function<void(haylen::math::DVec3 offset)> shiftOrigin;
        std::function<void(haylen::audio::SpatializerClient::Space space, const haylen::audio::SpatializerClient::Spatialization& settings)> setSpatialization;
        std::function<haylen::audio::SpatializerClient::Spatialization(haylen::audio::SpatializerClient::Space space)> getSpatialization;
        std::function<void(haylen::audio::SpatializerClient spatializer, HaylenOwner owner)> setSpatializer;
        std::function<void(std::span<const std::byte> data)> setHrtfSet;
        std::function<std::span<const std::byte>()> getHrtfSet;
        std::function<haylen::platform::AudioRouteClient::Headphones()> getHeadphones;
        std::function<haylen::audio::MixerClient::Format()> getFormat;
        std::function<haylen::audio::MixerClient::Speaker(std::uint32_t channel)> getSpeaker;
        std::function<bool()> hasDevice;
        std::function<bool()> isOutputAvailable;
        std::function<bool()> isOutputOpening;
        std::function<haylen::audio::MixerClient::OutputState()> getOutputState;
        std::function<float()> getOutputLatency;
        std::function<bool()> isOutputMuted;
        std::function<bool()> isInterrupted;
        std::function<void()> restartOutput;
        std::function<haylen::audio::TapClient(std::uint32_t capacityFrames)> openTap;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle play(haylen::audio::SoundClient sound, const haylen::audio::MixerClient::PlayOptions& options) override {
        calls.emplace_back("play");
        if (answers.play) {
            return answers.play(sound, options);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle playMusic(haylen::audio::SoundClient sound, const haylen::audio::MixerClient::MusicOptions& options) override {
        calls.emplace_back("playMusic");
        if (answers.playMusic) {
            return answers.playMusic(sound, options);
        }
        return {};
    }

    [[nodiscard]] haylen::audio::SoundClient getMusic() override {
        calls.emplace_back("getMusic");
        if (answers.getMusic) {
            return answers.getMusic();
        }
        return {};
    }

    [[nodiscard]] HaylenHandle playStream(haylen::audio::SoundStreamClient stream, const haylen::audio::MixerClient::PlayOptions& options) override {
        calls.emplace_back("playStream");
        if (answers.playStream) {
            return answers.playStream(stream, options);
        }
        return {};
    }

    void stopMusic(float fadeOut) override {
        calls.emplace_back("stopMusic");
        if (answers.stopMusic) {
            answers.stopMusic(fadeOut);
        }
    }

    void stop(HaylenHandle voice, float fadeOut) override {
        calls.emplace_back("stop");
        if (answers.stop) {
            answers.stop(voice, fadeOut);
        }
    }

    void stopAll(float fadeOut) override {
        calls.emplace_back("stopAll");
        if (answers.stopAll) {
            answers.stopAll(fadeOut);
        }
    }

    void pause(HaylenHandle voice) noexcept override {
        calls.emplace_back("pause");
        if (answers.pause) {
            answers.pause(voice);
        }
    }

    void resume(HaylenHandle voice) noexcept override {
        calls.emplace_back("resume");
        if (answers.resume) {
            answers.resume(voice);
        }
    }

    [[nodiscard]] bool isPaused(HaylenHandle voice) noexcept override {
        calls.emplace_back("isPaused");
        if (answers.isPaused) {
            return answers.isPaused(voice);
        }
        return {};
    }

    [[nodiscard]] bool isActive(HaylenHandle voice) noexcept override {
        calls.emplace_back("isActive");
        if (answers.isActive) {
            return answers.isActive(voice);
        }
        return {};
    }

    [[nodiscard]] haylen::core::ProcessMode getProcessMode(HaylenHandle voice) noexcept override {
        calls.emplace_back("getProcessMode");
        if (answers.getProcessMode) {
            return answers.getProcessMode(voice);
        }
        return {};
    }

    void setVolume(HaylenHandle voice, float volume) override {
        calls.emplace_back("setVolume");
        if (answers.setVolume) {
            answers.setVolume(voice, volume);
        }
    }

    [[nodiscard]] float getVolume(HaylenHandle voice) noexcept override {
        calls.emplace_back("getVolume");
        if (answers.getVolume) {
            return answers.getVolume(voice);
        }
        return {};
    }

    void setPitch(HaylenHandle voice, float pitch) override {
        calls.emplace_back("setPitch");
        if (answers.setPitch) {
            answers.setPitch(voice, pitch);
        }
    }

    [[nodiscard]] float getPitch(HaylenHandle voice) noexcept override {
        calls.emplace_back("getPitch");
        if (answers.getPitch) {
            return answers.getPitch(voice);
        }
        return {};
    }

    void setPan(HaylenHandle voice, float pan) override {
        calls.emplace_back("setPan");
        if (answers.setPan) {
            answers.setPan(voice, pan);
        }
    }

    [[nodiscard]] float getPan(HaylenHandle voice) noexcept override {
        calls.emplace_back("getPan");
        if (answers.getPan) {
            return answers.getPan(voice);
        }
        return {};
    }

    void setLowFrequencySend(HaylenHandle voice, float send) override {
        calls.emplace_back("setLowFrequencySend");
        if (answers.setLowFrequencySend) {
            answers.setLowFrequencySend(voice, send);
        }
    }

    [[nodiscard]] float getLowFrequencySend(HaylenHandle voice) noexcept override {
        calls.emplace_back("getLowFrequencySend");
        if (answers.getLowFrequencySend) {
            return answers.getLowFrequencySend(voice);
        }
        return {};
    }

    void setEmitter(HaylenHandle voice, const haylen::audio::SpatializerClient::Emitter& emitter) override {
        calls.emplace_back("setEmitter");
        if (answers.setEmitter) {
            answers.setEmitter(voice, emitter);
        }
    }

    [[nodiscard]] haylen::audio::SpatializerClient::Emitter getEmitter(HaylenHandle voice) override {
        calls.emplace_back("getEmitter");
        if (answers.getEmitter) {
            return answers.getEmitter(voice);
        }
        return {};
    }

    void setPanningModel(HaylenHandle voice, haylen::audio::MixerClient::PanningModel model) noexcept override {
        calls.emplace_back("setPanningModel");
        if (answers.setPanningModel) {
            answers.setPanningModel(voice, model);
        }
    }

    [[nodiscard]] haylen::audio::MixerClient::PanningModel getPanningModel(HaylenHandle voice) noexcept override {
        calls.emplace_back("getPanningModel");
        if (answers.getPanningModel) {
            return answers.getPanningModel(voice);
        }
        return {};
    }

    [[nodiscard]] haylen::audio::SpatializerClient::SpatialMix getSpatialMix(HaylenHandle voice) override {
        calls.emplace_back("getSpatialMix");
        if (answers.getSpatialMix) {
            return answers.getSpatialMix(voice);
        }
        return {};
    }

    void setCursor(HaylenHandle voice, float seconds) override {
        calls.emplace_back("setCursor");
        if (answers.setCursor) {
            answers.setCursor(voice, seconds);
        }
    }

    [[nodiscard]] float getCursor(HaylenHandle voice) noexcept override {
        calls.emplace_back("getCursor");
        if (answers.getCursor) {
            return answers.getCursor(voice);
        }
        return {};
    }

    void addEffect(HaylenHandle voice, haylen::audio::EffectClient effect) override {
        calls.emplace_back("addEffect");
        if (answers.addEffect) {
            answers.addEffect(voice, effect);
        }
    }

    void removeEffect(HaylenHandle voice, haylen::audio::EffectClient effect) override {
        calls.emplace_back("removeEffect");
        if (answers.removeEffect) {
            answers.removeEffect(voice, effect);
        }
    }

    void listEffects(HaylenHandle voice, HaylenSink effects) override {
        calls.emplace_back("listEffects");
        if (answers.listEffects) {
            answers.listEffects(voice, effects);
        }
    }

    void setOcclusion(HaylenHandle voice, const haylen::audio::MixerClient::Occlusion& occlusion) override {
        calls.emplace_back("setOcclusion");
        if (answers.setOcclusion) {
            answers.setOcclusion(voice, occlusion);
        }
    }

    [[nodiscard]] haylen::audio::MixerClient::Occlusion getOcclusion(HaylenHandle voice) noexcept override {
        calls.emplace_back("getOcclusion");
        if (answers.getOcclusion) {
            return answers.getOcclusion(voice);
        }
        return {};
    }

    void setSend(HaylenHandle voice, HaylenHandle bus, float level) override {
        calls.emplace_back("setSend");
        if (answers.setSend) {
            answers.setSend(voice, bus, level);
        }
    }

    [[nodiscard]] float getSend(HaylenHandle voice, HaylenHandle bus) override {
        calls.emplace_back("getSend");
        if (answers.getSend) {
            return answers.getSend(voice, bus);
        }
        return {};
    }

    void setVoiceBus(HaylenHandle voice, HaylenHandle bus) override {
        calls.emplace_back("setVoiceBus");
        if (answers.setVoiceBus) {
            answers.setVoiceBus(voice, bus);
        }
    }

    [[nodiscard]] HaylenHandle getVoiceBus(HaylenHandle voice) noexcept override {
        calls.emplace_back("getVoiceBus");
        if (answers.getVoiceBus) {
            return answers.getVoiceBus(voice);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle addZone(const haylen::audio::MixerClient::Zone& zone, HaylenOwner owner) override {
        calls.emplace_back("addZone");
        if (answers.addZone) {
            return answers.addZone(zone, owner);
        }
        return {};
    }

    void setZone(HaylenHandle zone, const haylen::audio::MixerClient::Zone& value) override {
        calls.emplace_back("setZone");
        if (answers.setZone) {
            answers.setZone(zone, value);
        }
    }

    [[nodiscard]] haylen::audio::MixerClient::Zone getZone(HaylenHandle zone) override {
        calls.emplace_back("getZone");
        if (answers.getZone) {
            return answers.getZone(zone);
        }
        return {};
    }

    void removeZone(HaylenHandle zone) override {
        calls.emplace_back("removeZone");
        if (answers.removeZone) {
            answers.removeZone(zone);
        }
    }

    void setLimit(haylen::audio::SoundClient sound, const haylen::audio::MixerClient::Limit& limit) override {
        calls.emplace_back("setLimit");
        if (answers.setLimit) {
            answers.setLimit(sound, limit);
        }
    }

    [[nodiscard]] haylen::audio::MixerClient::Limit getLimit(haylen::audio::SoundClient sound) override {
        calls.emplace_back("getLimit");
        if (answers.getLimit) {
            return answers.getLimit(sound);
        }
        return {};
    }

    void seedVariation(std::uint64_t seed) noexcept override {
        calls.emplace_back("seedVariation");
        if (answers.seedVariation) {
            answers.seedVariation(seed);
        }
    }

    [[nodiscard]] std::uint32_t getVoiceCount() noexcept override {
        calls.emplace_back("getVoiceCount");
        if (answers.getVoiceCount) {
            return answers.getVoiceCount();
        }
        return {};
    }

    [[nodiscard]] bool isPlaying() noexcept override {
        calls.emplace_back("isPlaying");
        if (answers.isPlaying) {
            return answers.isPlaying();
        }
        return {};
    }

    void pauseAll() noexcept override {
        calls.emplace_back("pauseAll");
        if (answers.pauseAll) {
            answers.pauseAll();
        }
    }

    void resumeAll() noexcept override {
        calls.emplace_back("resumeAll");
        if (answers.resumeAll) {
            answers.resumeAll();
        }
    }

    void setHoldingPlays(bool holding) noexcept override {
        calls.emplace_back("setHoldingPlays");
        if (answers.setHoldingPlays) {
            answers.setHoldingPlays(holding);
        }
    }

    [[nodiscard]] bool isHoldingPlays() noexcept override {
        calls.emplace_back("isHoldingPlays");
        if (answers.isHoldingPlays) {
            return answers.isHoldingPlays();
        }
        return {};
    }

    [[nodiscard]] HaylenHandle addBus(const haylen::audio::MixerClient::BusOptions& options, HaylenOwner owner) override {
        calls.emplace_back("addBus");
        if (answers.addBus) {
            return answers.addBus(options, owner);
        }
        return {};
    }

    void removeBus(HaylenHandle bus) override {
        calls.emplace_back("removeBus");
        if (answers.removeBus) {
            answers.removeBus(bus);
        }
    }

    [[nodiscard]] HaylenHandle findBus(std::string_view name) override {
        calls.emplace_back("findBus");
        if (answers.findBus) {
            return answers.findBus(name);
        }
        return {};
    }

    [[nodiscard]] std::string_view getBusName(HaylenHandle bus) override {
        calls.emplace_back("getBusName");
        if (answers.getBusName) {
            return answers.getBusName(bus);
        }
        return {};
    }

    void readBuses(HaylenSink buses) override {
        calls.emplace_back("readBuses");
        if (answers.readBuses) {
            answers.readBuses(buses);
        }
    }

    void readEmitters(HaylenSink emitters) override {
        calls.emplace_back("readEmitters");
        if (answers.readEmitters) {
            answers.readEmitters(emitters);
        }
    }

    void setBusVolume(HaylenHandle bus, float volume, float fadeSeconds) override {
        calls.emplace_back("setBusVolume");
        if (answers.setBusVolume) {
            answers.setBusVolume(bus, volume, fadeSeconds);
        }
    }

    [[nodiscard]] float getBusVolume(HaylenHandle bus) override {
        calls.emplace_back("getBusVolume");
        if (answers.getBusVolume) {
            return answers.getBusVolume(bus);
        }
        return {};
    }

    void muteBus(HaylenHandle bus) override {
        calls.emplace_back("muteBus");
        if (answers.muteBus) {
            answers.muteBus(bus);
        }
    }

    void unmuteBus(HaylenHandle bus) override {
        calls.emplace_back("unmuteBus");
        if (answers.unmuteBus) {
            answers.unmuteBus(bus);
        }
    }

    [[nodiscard]] bool isBusMuted(HaylenHandle bus) override {
        calls.emplace_back("isBusMuted");
        if (answers.isBusMuted) {
            return answers.isBusMuted(bus);
        }
        return {};
    }

    void setBusSession(HaylenHandle bus, haylen::audio::MixerClient::BusSession session) override {
        calls.emplace_back("setBusSession");
        if (answers.setBusSession) {
            answers.setBusSession(bus, session);
        }
    }

    [[nodiscard]] haylen::audio::MixerClient::BusSession getBusSession(HaylenHandle bus) override {
        calls.emplace_back("getBusSession");
        if (answers.getBusSession) {
            return answers.getBusSession(bus);
        }
        return {};
    }

    [[nodiscard]] bool isHoldingSession() noexcept override {
        calls.emplace_back("isHoldingSession");
        if (answers.isHoldingSession) {
            return answers.isHoldingSession();
        }
        return {};
    }

    void setBusProcessMode(HaylenHandle bus, haylen::core::ProcessMode mode) override {
        calls.emplace_back("setBusProcessMode");
        if (answers.setBusProcessMode) {
            answers.setBusProcessMode(bus, mode);
        }
    }

    [[nodiscard]] haylen::core::ProcessMode getBusProcessMode(HaylenHandle bus) override {
        calls.emplace_back("getBusProcessMode");
        if (answers.getBusProcessMode) {
            return answers.getBusProcessMode(bus);
        }
        return {};
    }

    void setBusPanningModel(HaylenHandle bus, haylen::audio::MixerClient::PanningModel model) override {
        calls.emplace_back("setBusPanningModel");
        if (answers.setBusPanningModel) {
            answers.setBusPanningModel(bus, model);
        }
    }

    [[nodiscard]] haylen::audio::MixerClient::PanningModel getBusPanningModel(HaylenHandle bus) override {
        calls.emplace_back("getBusPanningModel");
        if (answers.getBusPanningModel) {
            return answers.getBusPanningModel(bus);
        }
        return {};
    }

    void addBusEffect(HaylenHandle bus, haylen::audio::EffectClient effect) override {
        calls.emplace_back("addBusEffect");
        if (answers.addBusEffect) {
            answers.addBusEffect(bus, effect);
        }
    }

    void removeBusEffect(HaylenHandle bus, haylen::audio::EffectClient effect) override {
        calls.emplace_back("removeBusEffect");
        if (answers.removeBusEffect) {
            answers.removeBusEffect(bus, effect);
        }
    }

    void listBusEffects(HaylenHandle bus, HaylenSink effects) override {
        calls.emplace_back("listBusEffects");
        if (answers.listBusEffects) {
            answers.listBusEffects(bus, effects);
        }
    }

    void setListener(const haylen::audio::SpatializerClient::Listener& listener) override {
        calls.emplace_back("setListener");
        if (answers.setListener) {
            answers.setListener(listener);
        }
    }

    [[nodiscard]] haylen::audio::SpatializerClient::Listener getListener() noexcept override {
        calls.emplace_back("getListener");
        if (answers.getListener) {
            return answers.getListener();
        }
        return {};
    }

    void shiftOrigin(haylen::math::DVec3 offset) override {
        calls.emplace_back("shiftOrigin");
        if (answers.shiftOrigin) {
            answers.shiftOrigin(offset);
        }
    }

    void setSpatialization(haylen::audio::SpatializerClient::Space space, const haylen::audio::SpatializerClient::Spatialization& settings) override {
        calls.emplace_back("setSpatialization");
        if (answers.setSpatialization) {
            answers.setSpatialization(space, settings);
        }
    }

    [[nodiscard]] haylen::audio::SpatializerClient::Spatialization getSpatialization(haylen::audio::SpatializerClient::Space space) noexcept override {
        calls.emplace_back("getSpatialization");
        if (answers.getSpatialization) {
            return answers.getSpatialization(space);
        }
        return {};
    }

    void setSpatializer(haylen::audio::SpatializerClient spatializer, HaylenOwner owner) override {
        calls.emplace_back("setSpatializer");
        if (answers.setSpatializer) {
            answers.setSpatializer(spatializer, owner);
        }
    }

    void setHrtfSet(std::span<const std::byte> data) override {
        calls.emplace_back("setHrtfSet");
        if (answers.setHrtfSet) {
            answers.setHrtfSet(data);
        }
    }

    [[nodiscard]] std::span<const std::byte> getHrtfSet() override {
        calls.emplace_back("getHrtfSet");
        if (answers.getHrtfSet) {
            return answers.getHrtfSet();
        }
        return {};
    }

    [[nodiscard]] haylen::platform::AudioRouteClient::Headphones getHeadphones() noexcept override {
        calls.emplace_back("getHeadphones");
        if (answers.getHeadphones) {
            return answers.getHeadphones();
        }
        return {};
    }

    [[nodiscard]] haylen::audio::MixerClient::Format getFormat() noexcept override {
        calls.emplace_back("getFormat");
        if (answers.getFormat) {
            return answers.getFormat();
        }
        return {};
    }

    [[nodiscard]] haylen::audio::MixerClient::Speaker getSpeaker(std::uint32_t channel) override {
        calls.emplace_back("getSpeaker");
        if (answers.getSpeaker) {
            return answers.getSpeaker(channel);
        }
        return {};
    }

    [[nodiscard]] bool hasDevice() noexcept override {
        calls.emplace_back("hasDevice");
        if (answers.hasDevice) {
            return answers.hasDevice();
        }
        return {};
    }

    [[nodiscard]] bool isOutputAvailable() noexcept override {
        calls.emplace_back("isOutputAvailable");
        if (answers.isOutputAvailable) {
            return answers.isOutputAvailable();
        }
        return {};
    }

    [[nodiscard]] bool isOutputOpening() noexcept override {
        calls.emplace_back("isOutputOpening");
        if (answers.isOutputOpening) {
            return answers.isOutputOpening();
        }
        return {};
    }

    [[nodiscard]] haylen::audio::MixerClient::OutputState getOutputState() noexcept override {
        calls.emplace_back("getOutputState");
        if (answers.getOutputState) {
            return answers.getOutputState();
        }
        return {};
    }

    [[nodiscard]] float getOutputLatency() noexcept override {
        calls.emplace_back("getOutputLatency");
        if (answers.getOutputLatency) {
            return answers.getOutputLatency();
        }
        return {};
    }

    [[nodiscard]] bool isOutputMuted() noexcept override {
        calls.emplace_back("isOutputMuted");
        if (answers.isOutputMuted) {
            return answers.isOutputMuted();
        }
        return {};
    }

    [[nodiscard]] bool isInterrupted() noexcept override {
        calls.emplace_back("isInterrupted");
        if (answers.isInterrupted) {
            return answers.isInterrupted();
        }
        return {};
    }

    void restartOutput() override {
        calls.emplace_back("restartOutput");
        if (answers.restartOutput) {
            answers.restartOutput();
        }
    }

    [[nodiscard]] haylen::audio::TapClient openTap(std::uint32_t capacityFrames) override {
        calls.emplace_back("openTap");
        if (answers.openTap) {
            return answers.openTap(capacityFrames);
        }
        return {};
    }
};

} // namespace haylen::test
