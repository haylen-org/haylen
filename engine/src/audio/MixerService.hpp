#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "audio/ContractEffect.hpp"
#include "audio/ContractSoundStream.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/EffectClient.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/audio/MixerProvider.hpp"
#include "haylen/audio/SoundClient.hpp"
#include "haylen/audio/SoundStreamClient.hpp"
#include "haylen/audio/SpatializerClient.hpp"
#include "haylen/audio/TapClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/platform/AudioRouteClient.hpp"
#include "haylen/platform/AudioStream.hpp"

namespace haylen::core {
class Engine;
} // namespace haylen::core

namespace haylen::audio {

class SoundData;

// The provider of `haylen.audio.Mixer`, which plays through the mixer of the audio that the app chose for plugins of any language and for `haylen.audio`. It takes the sounds and the effects of the engine back as they are, plays the sounds of plugins as streamed sounds that read their streams, processes the effects of plugins through the contract and keeps one sound and one effect of the engine for each object of a plugin, so a limit, a removal and a second play find them again.
class MixerService final : public MixerProvider {
  public:
    // Takes the owners of the kernel, which turn the owners of the spatializers into their lifetimes, and the audio that the app chose, whose mixer it plays through, once the engine starts the plugin.
    void start(const core::Owners& value, Audio& chosen) noexcept {
        owners = value;
        audio = &chosen;
    }

    // Lets go of the owner of the spatializer and of the sounds and the effects of plugins once the plugin stops, before the mixer ends. Whoever still calls it then reaches the mixer that ended.
    void stop() noexcept;

    // Reports each effect of a plugin that answered a block of another size than it received as an error of the engine, once per frame, forgets the sounds and the effects that ended, and moves the frames that the live streams of plugins hold into the streams that their voices read.
    void update(core::Engine& engine);

    [[nodiscard]] HaylenHandle play(SoundClient sound, const MixerClient::PlayOptions& options) override;
    [[nodiscard]] HaylenHandle playMusic(SoundClient sound, const MixerClient::MusicOptions& options) override;
    [[nodiscard]] SoundClient getMusic() override;
    [[nodiscard]] HaylenHandle playStream(SoundStreamClient stream, const MixerClient::PlayOptions& options) override;
    void stopMusic(float fadeOut) override;
    void stop(HaylenHandle voice, float fadeOut) override;
    void stopAll(float fadeOut) override;
    void pause(HaylenHandle voice) noexcept override;
    void resume(HaylenHandle voice) noexcept override;
    [[nodiscard]] bool isPaused(HaylenHandle voice) noexcept override;
    [[nodiscard]] bool isActive(HaylenHandle voice) noexcept override;
    [[nodiscard]] core::ProcessMode getProcessMode(HaylenHandle voice) noexcept override;
    void setVolume(HaylenHandle voice, float volume) override;
    [[nodiscard]] float getVolume(HaylenHandle voice) noexcept override;
    void setPitch(HaylenHandle voice, float pitch) override;
    [[nodiscard]] float getPitch(HaylenHandle voice) noexcept override;
    void setPan(HaylenHandle voice, float pan) override;
    [[nodiscard]] float getPan(HaylenHandle voice) noexcept override;
    void setLowFrequencySend(HaylenHandle voice, float send) override;
    [[nodiscard]] float getLowFrequencySend(HaylenHandle voice) noexcept override;
    void setEmitter(HaylenHandle voice, const SpatializerClient::Emitter& emitter) override;
    [[nodiscard]] SpatializerClient::Emitter getEmitter(HaylenHandle voice) override;
    void setPanningModel(HaylenHandle voice, MixerClient::PanningModel model) noexcept override;
    [[nodiscard]] MixerClient::PanningModel getPanningModel(HaylenHandle voice) noexcept override;
    [[nodiscard]] SpatializerClient::SpatialMix getSpatialMix(HaylenHandle voice) override;
    void setTime(HaylenHandle voice, float seconds) override;
    [[nodiscard]] double getTime(HaylenHandle voice) noexcept override;
    void setOcclusion(HaylenHandle voice, const MixerClient::Occlusion& occlusion) override;
    [[nodiscard]] MixerClient::Occlusion getOcclusion(HaylenHandle voice) noexcept override;
    void setSend(HaylenHandle voice, HaylenHandle bus, float level) override;
    [[nodiscard]] float getSend(HaylenHandle voice, HaylenHandle bus) override;
    void setVoiceBus(HaylenHandle voice, HaylenHandle bus) override;
    [[nodiscard]] HaylenHandle getVoiceBus(HaylenHandle voice) noexcept override;
    HaylenHandle addZone(const MixerClient::Zone& zone, HaylenOwner owner) override;
    void setZone(HaylenHandle zone, const MixerClient::Zone& value) override;
    [[nodiscard]] MixerClient::Zone getZone(HaylenHandle zone) override;
    void removeZone(HaylenHandle zone) override;
    void addEffect(HaylenHandle voice, EffectClient effect) override;
    void removeEffect(HaylenHandle voice, EffectClient effect) override;
    void listEffects(HaylenHandle voice, HaylenSink effects) override;
    void setLimit(SoundClient sound, const MixerClient::Limit& limit) override;
    [[nodiscard]] MixerClient::Limit getLimit(SoundClient sound) override;
    void seedVariation(std::uint64_t seed) noexcept override;
    [[nodiscard]] std::uint32_t getVoiceCount() noexcept override;
    [[nodiscard]] bool isPlaying() noexcept override;
    void pauseAll() noexcept override;
    void resumeAll() noexcept override;
    void setHoldingPlays(bool holding) noexcept override;
    [[nodiscard]] bool isHoldingPlays() noexcept override;
    HaylenHandle addBus(const MixerClient::BusOptions& options, HaylenOwner owner) override;
    void removeBus(HaylenHandle bus) override;
    [[nodiscard]] HaylenHandle findBus(std::string_view name) override;
    [[nodiscard]] std::string_view getBusName(HaylenHandle bus) override;
    void readBuses(HaylenSink buses) override;
    void readEmitters(HaylenSink values) override;
    void setBusVolume(HaylenHandle bus, float volume, float fadeSeconds) override;
    [[nodiscard]] float getBusVolume(HaylenHandle bus) override;
    void muteBus(HaylenHandle bus) override;
    void unmuteBus(HaylenHandle bus) override;
    [[nodiscard]] bool isBusMuted(HaylenHandle bus) override;
    void setBusSession(HaylenHandle bus, MixerClient::BusSession session) override;
    [[nodiscard]] MixerClient::BusSession getBusSession(HaylenHandle bus) override;
    [[nodiscard]] bool isHoldingSession() noexcept override;
    void setBusProcessMode(HaylenHandle bus, core::ProcessMode mode) override;
    [[nodiscard]] core::ProcessMode getBusProcessMode(HaylenHandle bus) override;
    void setBusPanningModel(HaylenHandle bus, MixerClient::PanningModel model) override;
    [[nodiscard]] MixerClient::PanningModel getBusPanningModel(HaylenHandle bus) override;
    void addBusEffect(HaylenHandle bus, EffectClient effect) override;
    void removeBusEffect(HaylenHandle bus, EffectClient effect) override;
    void listBusEffects(HaylenHandle bus, HaylenSink effects) override;
    void setListener(const SpatializerClient::Listener& listener) override;
    [[nodiscard]] SpatializerClient::Listener getListener() noexcept override;
    void shiftOrigin(math::DVec3 offset) override;
    void setSpatialization(SpatializerClient::Space space, const SpatializerClient::Spatialization& settings) override;
    [[nodiscard]] SpatializerClient::Spatialization getSpatialization(SpatializerClient::Space space) noexcept override;
    void setSpatializer(SpatializerClient spatializer, HaylenOwner owner) override;
    void setHrtfSet(std::span<const std::byte> data) override;
    [[nodiscard]] std::span<const std::byte> getHrtfSet() override;
    [[nodiscard]] platform::AudioRouteClient::Headphones getHeadphones() noexcept override;
    [[nodiscard]] MixerClient::Format getFormat() noexcept override;
    [[nodiscard]] MixerClient::Speaker getSpeaker(std::uint32_t channel) override;
    [[nodiscard]] bool hasDevice() noexcept override;
    [[nodiscard]] bool isOutputAvailable() noexcept override;
    [[nodiscard]] bool isOutputOpening() noexcept override;
    [[nodiscard]] MixerClient::OutputState getOutputState() noexcept override;
    [[nodiscard]] float getOutputLatency() noexcept override;
    [[nodiscard]] bool isOutputMuted() noexcept override;
    [[nodiscard]] bool isInterrupted() noexcept override;
    void restartOutput() override;
    [[nodiscard]] TapClient openTap(const MixerClient::TapOptions& options) override;

  private:
    // A reference to a sound of a plugin that the streamed sound of the engine keeps, which it releases as the last voice and limit of the sound let go of it.
    class SharedSound final {
      public:
        explicit SharedSound(SoundClient sound) noexcept : client(sound) {}
        ~SharedSound();

        SharedSound(const SharedSound&) = delete;
        SharedSound& operator=(const SharedSound&) = delete;

        [[nodiscard]] const SoundClient& getClient() const noexcept {
            return client;
        }

      private:
        SoundClient client;
    };

    // A live stream of a plugin that the mixer of the engine plays, whose frames move in every frame into the stream of the engine that its voice reads, which holds a fifth of a second.
    struct PumpedStream {
        std::shared_ptr<ContractSoundStream> source;
        std::shared_ptr<platform::AudioStream> ring;
        Mixer::VoiceId voice = 0;
    };

    // Runs a call of the mixer and turns the values that it refuses into `invalid`.
    template <typename Call> static auto refuseInvalid(Call&& call);

    [[nodiscard]] Mixer& getMixer() const;

    // Returns the bus of a handle, and throws `core::ContractError` with `stale` for a handle that names no bus of the mixer now.
    [[nodiscard]] Mixer::BusId requireBus(HaylenHandle bus) const;
    [[nodiscard]] Sound toSound(SoundClient sound);

    // Takes an effect that a call hands the mixer to keep, which lets go of the lent object of an effect of the engine at once, since the mixer keeps the effect itself.
    [[nodiscard]] std::shared_ptr<Effect> takeEffect(EffectClient effect);
    [[nodiscard]] std::vector<std::shared_ptr<Effect>> takeEffects(std::span<const HaylenObject> effects);

    // Finds an effect that a call only names, such as one that it removes, without keeping its object, and throws `notFound` for an effect of a plugin that the mixer never took.
    [[nodiscard]] std::shared_ptr<Effect> findEffect(EffectClient effect) const;

    // Writes each effect into the sink, lending an effect of the engine for the write alone.
    static void writeEffects(const std::vector<std::shared_ptr<Effect>>& chain, HaylenSink sink);
    [[nodiscard]] Mixer::PlayOptions toPlayOptions(const MixerClient::PlayOptions& options, std::vector<std::shared_ptr<Effect>> effects) const;

    // Moves what the live stream of a plugin holds into the room of the stream of its voice.
    void pump(const PumpedStream& pumped);

    Audio* audio = nullptr;
    std::optional<core::Owners> owners;
    std::map<std::pair<const void*, void*>, std::weak_ptr<const SoundData>> sounds;
    std::map<std::pair<const void*, void*>, std::weak_ptr<ContractEffect>> pluginEffects;
    std::vector<Mixer::BusStats> busStats;
    std::vector<Emitter> emitters;
    core::Connection spatializerOwner;
    std::map<HaylenHandle, core::Connection> zoneOwners;
    std::vector<PumpedStream> pumpedStreams;

    // The frames that `pump` moves, which keeps its storage between frames.
    std::vector<float> pumpBlock;
};

} // namespace haylen::audio
