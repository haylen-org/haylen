#include "audio/MixerService.hpp"

#include <algorithm>
#include <cstddef>
#include <exception>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "audio/ContractSoundStream.hpp"
#include "audio/ContractSpatializer.hpp"
#include "audio/HrtfFile.hpp"
#include "audio/LentEffect.hpp"
#include "audio/LentSound.hpp"
#include "audio/LentTap.hpp"
#include "haylen/audio/ChannelLayout.hpp"
#include "haylen/audio/EffectObject.hpp"
#include "haylen/audio/HrtfSet.hpp"
#include "haylen/audio/LiveStream.hpp"
#include "haylen/audio/MixerValues.hpp"
#include "haylen/audio/PanSpatializer.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/ExceptionText.hpp"

namespace haylen::audio {

MixerService::SharedSound::~SharedSound() {
    client.release();
}

template <typename Call> auto MixerService::refuseInvalid(Call&& call) {
    try {
        return std::forward<Call>(call)();
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

void MixerService::stop() noexcept {
    spatializerOwner.disconnect();
    for (auto& [zone, owner] : zoneOwners) {
        owner.disconnect();
    }

    zoneOwners.clear();
    pumpedStreams.clear();
    sounds.clear();
    pluginEffects.clear();
    busStats.clear();
}

void MixerService::update(core::Engine& engine) {
    std::erase_if(sounds, [](const auto& entry) { return entry.second.expired(); });
    std::erase_if(pluginEffects, [](const auto& entry) { return entry.second.expired(); });

    for (const auto& [object, held] : pluginEffects) {
        const std::shared_ptr<ContractEffect> effect = held.lock();
        if (effect != nullptr && effect->takeWrongBlock()) {
            engine.reportError("An audio effect of a plugin answered a block of another size than it received, which the mixer played as silence.");
        }
    }

    std::erase_if(pumpedStreams, [this](const PumpedStream& pumped) { return !getMixer().isActive(pumped.voice); });

    // A stream that runs out may start the next one as it is read, which joins the end of the list and is read from the next frame on.
    const std::size_t count = pumpedStreams.size();
    for (std::size_t index = 0; index < count; ++index) {
        const PumpedStream pumped = pumpedStreams[index];
        try {
            pump(pumped);
        } catch (const std::exception& failure) {
            engine.reportError(std::format("A live audio stream of a plugin failed to read, so its voice stops. {}", core::ExceptionText::describe(failure)));
            getMixer().stop(pumped.voice);
        }
    }
}

// The mixer takes the effects of a voice before anything of the call can fail, so a call that fails lets go of each one.
HaylenHandle MixerService::play(SoundClient sound, const MixerClient::PlayOptions& options) {
    std::vector<std::shared_ptr<Effect>> effects = takeEffects(options.effects);
    const Sound played = toSound(sound);
    const Mixer::PlayOptions converted = toPlayOptions(options, std::move(effects));
    return refuseInvalid([&] { return getMixer().play(played, converted); });
}

HaylenHandle MixerService::playMusic(SoundClient sound, const MixerClient::MusicOptions& options) {
    const Sound played = toSound(sound);
    const std::optional<float> loopEnd = options.loopEnd > 0.0F ? std::optional(options.loopEnd) : std::nullopt;
    const Mixer::MusicOptions converted{.bus = requireBus(options.bus), .volume = options.volume, .fade = options.fade, .loop = options.loop, .startAt = options.startAt, .loopStart = options.loopStart, .loopEnd = loopEnd};
    return refuseInvalid([&] { return getMixer().playMusic(played, converted); });
}

// A track of the engine goes out as a new lent sound, which the caller releases.
SoundClient MixerService::getMusic() {
    Sound music = getMixer().getMusic();
    if (!music.isValid()) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "No music track plays.");
    }

    return LentSound::lend(std::move(music));
}

// A stream of the engine plays as it is, and a stream of a plugin plays through a stream of the engine that `update` fills from the next frame on, since the mixing thread reads only what waits in memory.
HaylenHandle MixerService::playStream(SoundStreamClient stream, const MixerClient::PlayOptions& options) {
    std::vector<std::shared_ptr<Effect>> effects = takeEffects(options.effects);
    if (std::shared_ptr<platform::AudioStream> found = LiveStream::find(stream)) {
        stream.release();
        const Mixer::PlayOptions converted = toPlayOptions(options, std::move(effects));
        return refuseInvalid([&] { return getMixer().play(found, converted); });
    }

    auto source = std::make_shared<ContractSoundStream>(stream);
    const Mixer::PlayOptions converted = toPlayOptions(options, std::move(effects));
    const std::size_t capacity = std::max<std::size_t>(source->getSampleRate() / 5, 1);
    auto ring = std::make_shared<platform::AudioStream>(source->getSampleRate(), source->getChannels(), platform::AudioStream::Format::Float32, capacity);
    const Mixer::VoiceId voice = refuseInvalid([&] { return getMixer().play(ring, converted); });
    pumpedStreams.push_back({.source = std::move(source), .ring = std::move(ring), .voice = voice});
    return voice;
}

void MixerService::pump(const PumpedStream& pumped) {
    const std::size_t channels = pumped.ring->getChannels();
    const std::size_t room = pumped.ring->getCapacity() - pumped.ring->getBufferedFrames();
    if (room == 0) {
        return;
    }

    if (pumpBlock.size() < room * channels) {
        pumpBlock.resize(room * channels);
    }

    const std::uint64_t frames = pumped.source->read(std::span<float>(pumpBlock).first(room * channels));
    static_cast<void>(pumped.ring->push(std::span<const float>(pumpBlock).first(static_cast<std::size_t>(frames) * channels)));
}

void MixerService::stopMusic(float fadeOut) {
    refuseInvalid([&] { getMixer().stopMusic(fadeOut); });
}

void MixerService::stop(HaylenHandle voice, float fadeOut) {
    refuseInvalid([&] { getMixer().stop(voice, fadeOut); });
}

void MixerService::stopAll(float fadeOut) {
    refuseInvalid([&] { getMixer().stopAll(fadeOut); });
}

void MixerService::pause(HaylenHandle voice) noexcept {
    getMixer().setPaused(voice, true);
}

void MixerService::resume(HaylenHandle voice) noexcept {
    getMixer().setPaused(voice, false);
}

bool MixerService::isPaused(HaylenHandle voice) noexcept {
    return getMixer().isPaused(voice);
}

bool MixerService::isActive(HaylenHandle voice) noexcept {
    return getMixer().isActive(voice);
}

void MixerService::setVolume(HaylenHandle voice, float volume) {
    refuseInvalid([&] { getMixer().setVolume(voice, volume); });
}

float MixerService::getVolume(HaylenHandle voice) noexcept {
    return getMixer().getVolume(voice);
}

void MixerService::setPitch(HaylenHandle voice, float pitch) {
    refuseInvalid([&] { getMixer().setPitch(voice, pitch); });
}

float MixerService::getPitch(HaylenHandle voice) noexcept {
    return getMixer().getPitch(voice);
}

void MixerService::setPan(HaylenHandle voice, float pan) {
    refuseInvalid([&] { getMixer().setPan(voice, pan); });
}

float MixerService::getPan(HaylenHandle voice) noexcept {
    return getMixer().getPan(voice);
}

void MixerService::setLowFrequencySend(HaylenHandle voice, float send) {
    refuseInvalid([&] { getMixer().setLowFrequencySend(voice, send); });
}

float MixerService::getLowFrequencySend(HaylenHandle voice) noexcept {
    return getMixer().getLowFrequencySend(voice);
}

void MixerService::setEmitter(HaylenHandle voice, const SpatializerClient::Emitter& emitter) {
    refuseInvalid([&] { getMixer().setEmitter(voice, MixerValues::toEmitter(emitter)); });
}

SpatializerClient::Emitter MixerService::getEmitter(HaylenHandle voice) {
    const std::optional<Emitter> emitter = getMixer().getEmitter(voice);
    if (!emitter) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The voice {} is not positional.", voice));
    }

    return MixerValues::fromEmitter(*emitter);
}

void MixerService::setPanningModel(HaylenHandle voice, MixerClient::PanningModel model) noexcept {
    getMixer().setPanningModel(voice, model);
}

MixerClient::PanningModel MixerService::getPanningModel(HaylenHandle voice) noexcept {
    return getMixer().getPanningModel(voice);
}

SpatializerClient::SpatialMix MixerService::getSpatialMix(HaylenHandle voice) {
    const std::optional<Spatializer::Mix> mix = getMixer().getSpatialMix(voice);
    if (!mix) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The voice {} is not positional.", voice));
    }

    return MixerValues::fromMix(*mix);
}

void MixerService::setTime(HaylenHandle voice, float seconds) {
    refuseInvalid([&] { getMixer().setTime(voice, seconds); });
}

double MixerService::getTime(HaylenHandle voice) noexcept {
    return getMixer().getTime(voice);
}

void MixerService::addEffect(HaylenHandle voice, EffectClient effect) {
    std::shared_ptr<Effect> added = takeEffect(effect);
    refuseInvalid([&] { getMixer().addEffect(voice, std::move(added)); });
}

void MixerService::removeEffect(HaylenHandle voice, EffectClient effect) {
    const std::shared_ptr<Effect> removed = findEffect(effect);
    getMixer().removeEffect(voice, *removed);
}

void MixerService::listEffects(HaylenHandle voice, HaylenSink effects) {
    writeEffects(getMixer().getEffects(voice), effects);
}

core::ProcessMode MixerService::getProcessMode(HaylenHandle voice) noexcept {
    return getMixer().getProcessMode(voice);
}

void MixerService::setLimit(SoundClient sound, const MixerClient::Limit& limit) {
    const Sound limited = toSound(sound);
    refuseInvalid([&] { getMixer().setLimit(limited, MixerValues::toLimit(limit)); });
}

MixerClient::Limit MixerService::getLimit(SoundClient sound) {
    const std::optional<Mixer::Limit> limit = getMixer().getLimit(toSound(sound));
    if (!limit) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The sound has no limit.");
    }

    return MixerValues::fromLimit(*limit);
}

void MixerService::seedVariation(std::uint64_t seed) noexcept {
    getMixer().seedVariation(seed);
}

std::uint32_t MixerService::getVoiceCount() noexcept {
    return static_cast<std::uint32_t>(getMixer().getVoiceCount());
}

bool MixerService::isPlaying() noexcept {
    return getMixer().isPlaying();
}

void MixerService::pauseAll() noexcept {
    getMixer().pauseAll();
}

void MixerService::resumeAll() noexcept {
    getMixer().resumeAll();
}

void MixerService::setHoldingPlays(bool holding) noexcept {
    getMixer().setHoldingPlays(holding);
}

bool MixerService::isHoldingPlays() noexcept {
    return getMixer().isHoldingPlays();
}

// Buses may leave, so a handle that named one before answers `stale`.
Mixer::BusId MixerService::requireBus(HaylenHandle bus) const {
    const Mixer::BusId target = MixerValues::toBus(bus);
    if (!getMixer().hasBus(target)) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The bus {} was removed or never added. Ask for it again with \"findBus\".", bus));
    }

    return target;
}

HaylenHandle MixerService::addBus(const MixerClient::BusOptions& options, HaylenOwner owner) {
    const Mixer::BusId parent = requireBus(options.parent);
    const core::Lifetime lifetime = owners->toLifetime(owner);
    return MixerValues::fromBus(refuseInvalid([&] { return getMixer().addBus(std::string(options.name), {.parent = parent, .owner = lifetime}); }));
}

void MixerService::removeBus(HaylenHandle bus) {
    const Mixer::BusId target = requireBus(bus);
    refuseInvalid([&] { getMixer().removeBus(target); });
}

HaylenHandle MixerService::findBus(std::string_view name) {
    const std::optional<Mixer::BusId> bus = getMixer().findBus(name);
    if (!bus) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The mixer has no bus named \"{}\". Add it with \"addBus\" first.", name));
    }

    return MixerValues::fromBus(*bus);
}

// The statistics live in storage that the service keeps, so a listing allocates nothing once it grew, and the names stay valid while the sink reads them.
void MixerService::readBuses(HaylenSink buses) {
    getMixer().readBusStats(busStats);
    for (const Mixer::BusStats& stats : busStats) {
        const MixerClient::BusStats item{.bus = MixerValues::fromBus(stats.bus), .name = stats.name, .voices = static_cast<std::uint32_t>(stats.voices), .playing = static_cast<std::uint32_t>(stats.playing), .paused = static_cast<std::uint32_t>(stats.paused), .processing = stats.processing, .next = nullptr};
        const HaylenAudioMixerBusStats written = MixerClient::BusStats::toC(item);
        buses.write(buses.user, &written);
    }
}

void MixerService::readEmitters(HaylenSink values) {
    getMixer().readEmitters(emitters);
    for (const Emitter& emitter : emitters) {
        const HaylenAudioSpatializerEmitter written = SpatializerClient::Emitter::toC(MixerValues::fromEmitter(emitter));
        values.write(values.user, &written);
    }
}

void MixerService::setBusVolume(HaylenHandle bus, float volume, float fadeSeconds) {
    const Mixer::BusId target = requireBus(bus);
    refuseInvalid([&] { getMixer().setBusVolume(target, volume, fadeSeconds); });
}

float MixerService::getBusVolume(HaylenHandle bus) {
    const Mixer::BusId target = requireBus(bus);
    return refuseInvalid([&] { return getMixer().getBusVolume(target); });
}

void MixerService::muteBus(HaylenHandle bus) {
    const Mixer::BusId target = requireBus(bus);
    refuseInvalid([&] { getMixer().setBusMuted(target, true); });
}

void MixerService::unmuteBus(HaylenHandle bus) {
    const Mixer::BusId target = requireBus(bus);
    refuseInvalid([&] { getMixer().setBusMuted(target, false); });
}

bool MixerService::isBusMuted(HaylenHandle bus) {
    const Mixer::BusId target = requireBus(bus);
    return refuseInvalid([&] { return getMixer().isBusMuted(target); });
}

void MixerService::setBusSession(HaylenHandle bus, MixerClient::BusSession session) {
    const Mixer::BusId target = requireBus(bus);
    refuseInvalid([&] { getMixer().setBusSession(target, session); });
}

MixerClient::BusSession MixerService::getBusSession(HaylenHandle bus) {
    const Mixer::BusId target = requireBus(bus);
    return refuseInvalid([&] { return getMixer().getBusSession(target); });
}

bool MixerService::isHoldingSession() noexcept {
    return getMixer().isHoldingSession();
}

void MixerService::setBusProcessMode(HaylenHandle bus, core::ProcessMode mode) {
    const Mixer::BusId target = requireBus(bus);
    refuseInvalid([&] { getMixer().setBusProcessMode(target, mode); });
}

core::ProcessMode MixerService::getBusProcessMode(HaylenHandle bus) {
    const Mixer::BusId target = requireBus(bus);
    return refuseInvalid([&] { return getMixer().getBusProcessMode(target); });
}

void MixerService::setBusPanningModel(HaylenHandle bus, MixerClient::PanningModel model) {
    const Mixer::BusId target = requireBus(bus);
    refuseInvalid([&] { getMixer().setBusPanningModel(target, model); });
}

MixerClient::PanningModel MixerService::getBusPanningModel(HaylenHandle bus) {
    const Mixer::BusId target = requireBus(bus);
    return refuseInvalid([&] { return getMixer().getBusPanningModel(target); });
}

void MixerService::addBusEffect(HaylenHandle bus, EffectClient effect) {
    // The mixer takes the effect first, so a call that names no bus releases it too.
    std::shared_ptr<Effect> added = takeEffect(effect);
    const Mixer::BusId target = requireBus(bus);
    refuseInvalid([&] { getMixer().addBusEffect(target, std::move(added)); });
}

void MixerService::removeBusEffect(HaylenHandle bus, EffectClient effect) {
    const Mixer::BusId target = requireBus(bus);
    const std::shared_ptr<Effect> removed = findEffect(effect);
    refuseInvalid([&] { getMixer().removeBusEffect(target, *removed); });
}

void MixerService::listBusEffects(HaylenHandle bus, HaylenSink effects) {
    const Mixer::BusId target = requireBus(bus);
    writeEffects(getMixer().getBusEffects(target), effects);
}

std::string_view MixerService::getBusName(HaylenHandle bus) {
    const Mixer::BusId target = requireBus(bus);
    return getMixer().getBusName(target);
}

void MixerService::setListener(const SpatializerClient::Listener& listener) {
    refuseInvalid([&] { getMixer().setListener(MixerValues::toListener(listener)); });
}

SpatializerClient::Listener MixerService::getListener() noexcept {
    return MixerValues::fromListener(getMixer().getListener());
}

void MixerService::shiftOrigin(math::DVec3 offset) {
    refuseInvalid([&] { getMixer().shiftOrigin(offset); });
}

void MixerService::setSpatialization(SpatializerClient::Space space, const SpatializerClient::Spatialization& settings) {
    refuseInvalid([&] { getMixer().setSpatialization(space, MixerValues::toSpatialization(settings)); });
}

SpatializerClient::Spatialization MixerService::getSpatialization(SpatializerClient::Space space) noexcept {
    return MixerValues::fromSpatialization(getMixer().getSpatialization(space));
}

void MixerService::setOcclusion(HaylenHandle voice, const MixerClient::Occlusion& occlusion) {
    refuseInvalid([&] { getMixer().setOcclusion(voice, {.direct = occlusion.direct, .reverb = occlusion.reverb}); });
}

MixerClient::Occlusion MixerService::getOcclusion(HaylenHandle voice) noexcept {
    const Mixer::Occlusion occlusion = getMixer().getOcclusion(voice);
    return {.direct = occlusion.direct, .reverb = occlusion.reverb, .next = nullptr};
}

void MixerService::setSend(HaylenHandle voice, HaylenHandle bus, float level) {
    const Mixer::BusId target = requireBus(bus);
    refuseInvalid([&] { getMixer().setSend(voice, target, level); });
}

float MixerService::getSend(HaylenHandle voice, HaylenHandle bus) {
    const Mixer::BusId target = requireBus(bus);
    return refuseInvalid([&] { return getMixer().getSend(voice, target); });
}

void MixerService::setVoiceBus(HaylenHandle voice, HaylenHandle bus) {
    const Mixer::BusId target = requireBus(bus);
    refuseInvalid([&] { getMixer().setVoiceBus(voice, target); });
}

HaylenHandle MixerService::getVoiceBus(HaylenHandle voice) noexcept {
    const std::optional<Mixer::BusId> bus = getMixer().getVoiceBus(voice);
    return bus ? MixerValues::fromBus(*bus) : 0;
}

// The zone leaves with its owner, and a zone that the caller removes first takes the action of its owner with it.
HaylenHandle MixerService::addZone(const MixerClient::Zone& zone, HaylenOwner owner) {
    const Mixer::Zone converted = MixerValues::toZone(zone);
    const core::Lifetime lifetime = owners->toLifetime(owner);
    const Mixer::ZoneId id = refuseInvalid([&] { return getMixer().addZone(converted); });
    if (owner == 0) {
        return id;
    }

    // clang-format off
    zoneOwners.emplace(id, lifetime.onEnd([this, id] {
        zoneOwners.erase(id);
        getMixer().removeZone(id);
    }));
    // clang-format on

    return id;
}

void MixerService::setZone(HaylenHandle zone, const MixerClient::Zone& value) {
    if (!getMixer().getZone(zone)) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The audio zone {} was removed or never added.", zone));
    }

    const Mixer::Zone converted = MixerValues::toZone(value);
    refuseInvalid([&] { getMixer().setZone(zone, converted); });
}

MixerClient::Zone MixerService::getZone(HaylenHandle zone) {
    const std::optional<Mixer::Zone> found = getMixer().getZone(zone);
    if (!found) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The audio zone {} was removed or never added.", zone));
    }

    return MixerValues::fromZone(*found);
}

void MixerService::removeZone(HaylenHandle zone) {
    if (!getMixer().getZone(zone)) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The audio zone {} was removed or never added.", zone));
    }

    if (const auto found = zoneOwners.find(zone); found != zoneOwners.end()) {
        found->second.disconnect();
        zoneOwners.erase(found);
    }

    getMixer().removeZone(zone);
}

// The built-in spatializer places the voices again once the owner of the spatializer of a plugin ends, unless another spatializer took its place before.
void MixerService::setSpatializer(SpatializerClient spatializer, HaylenOwner owner) {
    const core::Lifetime lifetime = owners->toLifetime(owner);
    spatializerOwner.disconnect();
    std::shared_ptr<Spatializer> placed = std::make_shared<ContractSpatializer>(spatializer);
    getMixer().setSpatializer(placed);
    if (owner == 0) {
        return;
    }

    const std::weak_ptr<Spatializer> watched = placed;
    // clang-format off
    spatializerOwner = lifetime.onEnd([this, watched] {
        if (getMixer().getSpatializer() == watched.lock()) {
            getMixer().setSpatializer(std::make_shared<PanSpatializer>());
        }
    });
    // clang-format on
}

void MixerService::setHrtfSet(std::span<const std::byte> data) {
    if (data.empty()) {
        getMixer().setHrtfSet(nullptr);
        return;
    }

    const std::span<const std::uint8_t> bytes(reinterpret_cast<const std::uint8_t*>(data.data()), data.size());
    try {
        getMixer().setHrtfSet(std::make_shared<const HrtfSet>(HrtfFile::decode(bytes, "setHrtfSet")));
    } catch (const std::exception& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, core::ExceptionText::describe(failure));
    }
}

// The set of the engine keeps the file that made it, so its bytes stay valid while the mixer keeps the set.
std::span<const std::byte> MixerService::getHrtfSet() {
    const std::shared_ptr<const HrtfSet>& set = getMixer().getHrtfSet();
    return set != nullptr ? set->getFile() : std::span<const std::byte>();
}

platform::AudioRouteClient::Headphones MixerService::getHeadphones() noexcept {
    return getMixer().getHeadphones();
}

MixerClient::Format MixerService::getFormat() noexcept {
    return {.sampleRate = getMixer().getSampleRate(), .channels = getMixer().getChannels(), .next = nullptr};
}

MixerClient::Speaker MixerService::getSpeaker(std::uint32_t channel) {
    const std::vector<ChannelLayout::Speaker>& speakers = getMixer().getLayout().getSpeakers();
    if (channel >= speakers.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The mix has {} channels, so it has no channel {}.", speakers.size(), channel));
    }

    return speakers[channel];
}

bool MixerService::hasDevice() noexcept {
    return getMixer().hasDevice();
}

bool MixerService::isOutputAvailable() noexcept {
    return getMixer().isOutputAvailable();
}

bool MixerService::isOutputOpening() noexcept {
    return getMixer().isOutputOpening();
}

MixerClient::OutputState MixerService::getOutputState() noexcept {
    return getMixer().getOutputState();
}

float MixerService::getOutputLatency() noexcept {
    return getMixer().getOutputLatency();
}

bool MixerService::isOutputMuted() noexcept {
    return getMixer().isOutputMuted();
}

bool MixerService::isInterrupted() noexcept {
    return getMixer().isInterrupted();
}

void MixerService::restartOutput() {
    getMixer().restartOutput();
}

TapClient MixerService::openTap(const MixerClient::TapOptions& options) {
    const Mixer::BusId bus = options.bus == 0 ? Mixer::kMaster : requireBus(options.bus);
    std::shared_ptr<Tap> tap;
    try {
        tap = getMixer().openTap(options.capacityFrames, bus);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    } catch (const std::length_error& failure) {
        throw core::ContractError(HAYLEN_RESULT_OUT_OF_MEMORY, failure.what());
    }

    return LentTap::lend(std::move(tap));
}

Mixer& MixerService::getMixer() const {
    return audio->getMixer();
}

// A sound of a plugin becomes a streamed sound that keeps a reference of its own, and every later call with the same object finds that sound while it lives.
Sound MixerService::toSound(SoundClient sound) {
    Sound found = LentSound::find(sound);
    if (found.isValid()) {
        return found;
    }

    const HaylenObject object = sound.getObject();
    const std::pair<const void*, void*> key{object.table, object.self};
    if (const auto known = sounds.find(key); known != sounds.end()) {
        if (std::shared_ptr<const SoundData> data = known->second.lock()) {
            return Sound(std::move(data));
        }
    }

    const std::shared_ptr<const SharedSound> shared = std::make_shared<const SharedSound>(sound.share());
    // clang-format off
    Sound made = refuseInvalid([&] {
        return Sound::fromStreams([shared] {
            return std::make_unique<ContractSoundStream>(shared->getClient().open());
        });
    });
    // clang-format on
    sounds.insert_or_assign(key, made.getData());
    return made;
}

// An effect of a plugin keeps its object until the mixer lets go of it, and every later call with the same object finds that effect while it lives.
std::shared_ptr<Effect> MixerService::takeEffect(EffectClient effect) {
    if (std::shared_ptr<Effect> found = LentEffect::find(effect)) {
        effect.release();
        return found;
    }

    const HaylenObject object = effect.getObject();
    const std::pair<const void*, void*> key{object.table, object.self};
    if (const auto known = pluginEffects.find(key); known != pluginEffects.end()) {
        if (std::shared_ptr<ContractEffect> held = known->second.lock()) {
            return held;
        }
    }

    std::shared_ptr<ContractEffect> made = std::make_shared<ContractEffect>(effect);
    pluginEffects.insert_or_assign(key, made);
    return made;
}

std::shared_ptr<Effect> MixerService::findEffect(EffectClient effect) const {
    if (std::shared_ptr<Effect> found = LentEffect::find(effect)) {
        return found;
    }

    const HaylenObject object = effect.getObject();
    if (const auto known = pluginEffects.find({object.table, object.self}); known != pluginEffects.end()) {
        if (std::shared_ptr<ContractEffect> held = known->second.lock()) {
            return held;
        }
    }

    throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The mixer processes no such audio effect.");
}

// An effect of a plugin goes out as the object that the plugin gave, and an effect of the engine as an object lent for the write, which the sink must not keep.
void MixerService::writeEffects(const std::vector<std::shared_ptr<Effect>>& chain, HaylenSink sink) {
    for (const std::shared_ptr<Effect>& effect : chain) {
        if (const auto* contract = dynamic_cast<const ContractEffect*>(effect.get())) {
            const HaylenAudioMixerEffectEntry written = MixerClient::EffectEntry::toC({.effect = contract->getClient(), .next = nullptr});
            sink.write(sink.user, &written);
            continue;
        }

        const EffectObject lent(effect);
        const HaylenAudioMixerEffectEntry written = MixerClient::EffectEntry::toC({.effect = lent.getClient(), .next = nullptr});
        sink.write(sink.user, &written);
    }
}

std::vector<std::shared_ptr<Effect>> MixerService::takeEffects(std::span<const HaylenObject> effects) {
    std::vector<std::shared_ptr<Effect>> taken;
    taken.reserve(effects.size());
    for (const HaylenObject object : effects) {
        taken.push_back(takeEffect(EffectClient(object)));
    }

    return taken;
}

Mixer::PlayOptions MixerService::toPlayOptions(const MixerClient::PlayOptions& options, std::vector<std::shared_ptr<Effect>> effects) const {
    if (options.priority > std::numeric_limits<std::uint8_t>::max()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The priority {} of a voice lies above 255.", options.priority));
    }

    Mixer::PlayOptions converted{.bus = requireBus(options.bus), .volume = options.volume, .pitch = options.pitch, .pitchVariation = options.pitchVariation, .pan = options.pan, .lowFrequencySend = options.lowFrequencySend, .loop = options.loop, .fadeIn = options.fadeIn, .startAt = options.startAt, .processMode = options.processMode, .effects = std::move(effects), .priority = static_cast<std::uint8_t>(options.priority), .loopStart = options.loopStart, .panningModel = options.panningModel};
    if (options.positional) {
        converted.emitter = MixerValues::toEmitter(options.emitter);
    }

    if (options.loopEnd > 0.0F) {
        converted.loopEnd = options.loopEnd;
    }

    return converted;
}

} // namespace haylen::audio
