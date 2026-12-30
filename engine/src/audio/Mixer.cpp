#include "haylen/audio/Mixer.hpp"

#include <miniaudio.h>

#include <algorithm>
#include <cmath>
#include <exception>
#include <stdexcept>
#include <string>
#include <utility>

#include "audio/MixerState.hpp"
#include "audio/SoundData.hpp"
#include "audio/StreamSource.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/math/AngleLimit.hpp"

namespace haylen::audio {

const Mixer::PlayOptions Mixer::kDefaultPlayOptions{};
const Mixer::MusicOptions Mixer::kDefaultMusicOptions{};

Mixer::Mixer(const Setup& setup, core::JobSystem& jobs) {
    if (setup.sampleRate == 0 || setup.maxVoices == 0) {
        throw std::invalid_argument("Audio needs a sample rate and room for at least one voice.");
    }

    state = std::make_unique<MixerState>(setup, jobs);
    state->maxVoices = setup.maxVoices;
    state->maxBinauralVoices = setup.maxBinauralVoices;
    state->startEngine(setup.sampleRate);

    // The buses take their ids in the order they are made, which the constants of the mixer name.
    state->addBus("master", nullptr);
    MixerState::Bus& master = state->getBus(kMaster);
    for (const char* name : {"music", "sfx", "ui", "ambience"}) {
        state->addBus(name, &master);
    }

    state->getBus(kMusic).processMode = core::ProcessMode::Always;
    state->getBus(kUi).processMode = core::ProcessMode::Always;
    state->getBus(kSfx).processMode = core::ProcessMode::Pausable;
    state->getBus(kAmbience).processMode = core::ProcessMode::Pausable;
    state->output.start(state->engine, state->taps);
}

Mixer::~Mixer() = default;

void Mixer::requireFinite(float value, const char* name) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument(std::string("Audio needs a finite ") + name + ".");
    }
}

void Mixer::requireShare(float value, const char* name) {
    if (!(value >= 0.0F && value <= 1.0F)) {
        throw std::invalid_argument(std::string("Audio needs a ") + name + " from 0 to 1.");
    }
}

void Mixer::requireFade(float seconds) {
    if (!(seconds >= 0.0F && seconds <= kMaxFadeSeconds)) {
        throw std::invalid_argument("Audio needs a fade from 0 to " + std::to_string(static_cast<int>(kMaxFadeSeconds)) + " seconds.");
    }
}

void Mixer::requirePitch(float value) {
    if (!(value > 0.0F) || !std::isfinite(value)) {
        throw std::invalid_argument("Audio needs a finite pitch above 0.");
    }
}

void Mixer::requirePosition(math::Vec3 position) {
    if (!position.isFinite()) {
        throw std::invalid_argument("Audio needs a finite position.");
    }
}

void Mixer::requireEmitter(const Emitter& emitter) {
    requirePosition(emitter.position);

    if (emitter.velocity && !emitter.velocity->isFinite()) {
        throw std::invalid_argument("Audio needs a finite velocity.");
    }

    if (!emitter.direction.isFinite() || emitter.direction.isZero()) {
        throw std::invalid_argument("The direction of an audio emitter must be finite and not zero.");
    }

    const Emitter::Cone& cone = emitter.cone;
    const bool angles = cone.innerAngle >= 0.0F && cone.outerAngle >= cone.innerAngle && math::AngleLimit::fullTurn().holds(cone.outerAngle);
    const bool gains = cone.outerGain >= 0.0F && cone.outerGain <= 1.0F && cone.outerHighGain >= 0.0F && cone.outerHighGain <= 1.0F;
    if (!angles || !gains) {
        throw std::invalid_argument("The cone of an audio emitter needs angles of 0 <= inner <= outer <= a full turn in radians and outer gains from 0 to 1.");
    }

    if (emitter.falloff) {
        requireFalloff(*emitter.falloff);
    }
}

void Mixer::requireFalloff(const Emitter::Falloff& falloff) {
    for (const float setting : {falloff.minDistance, falloff.maxDistance, falloff.rolloff}) {
        requireFinite(setting, "spatialization setting");
    }

    if (falloff.minDistance < 0.0F || falloff.maxDistance <= falloff.minDistance) {
        throw std::invalid_argument("Audio attenuation needs 0 <= minimum distance < maximum distance.");
    }

    if (falloff.model != Spatialization::Model::Linear && falloff.minDistance <= 0.0F) {
        throw std::invalid_argument("The inverse and exponential audio models need a minimum distance above 0.");
    }

    if (falloff.rolloff < 0.0F) {
        throw std::invalid_argument("The rolloff of an audio emitter cannot be negative.");
    }
}

void Mixer::requirePlayOptions(const PlayOptions& options) {
    requireFinite(options.volume, "volume");
    requirePitch(options.pitch);

    if (!(options.pitchVariation >= 0.0F) || (options.pitchVariation > 0.0F && options.pitchVariation >= options.pitch)) {
        throw std::invalid_argument("A pitch variation must be at least 0 and smaller than the pitch.");
    }

    requireFinite(options.pan, "pan");
    requireShare(options.lowFrequencySend, "low-frequency send");
    requireFade(options.fadeIn);
    requireFinite(options.startAt, "start time");

    if (options.emitter) {
        requireEmitter(*options.emitter);
    }
}

std::uint64_t Mixer::toFrame(float seconds, std::uint32_t sampleRate) noexcept {
    return static_cast<std::uint64_t>(std::llround(static_cast<double>(seconds) * static_cast<double>(sampleRate)));
}

void Mixer::requireLoop(const PlayOptions& options, float duration, std::uint32_t sampleRate) {
    const float end = options.loopEnd.value_or(duration);
    if (!std::isfinite(options.loopStart) || !std::isfinite(end) || options.loopStart < 0.0F || end <= options.loopStart || end > duration + 1.0e-4F) {
        throw std::invalid_argument("A loop needs 0 <= loopStart < loopEnd <= the length of the sound.");
    }

    // The voice repeats whole frames, and a loop that rounds to none would repeat nothing forever.
    if (toFrame(end, sampleRate) <= toFrame(options.loopStart, sampleRate)) {
        throw std::invalid_argument("A loop needs to span at least one frame of the sound.");
    }
}

Mixer::VoiceId Mixer::play(const Sound& sound, const PlayOptions& options) {
    if (!sound.isValid()) {
        throw std::invalid_argument("Cannot play an empty sound.");
    }

    requirePlayOptions(options);
    const std::shared_ptr<const SoundData::Content> content = sound.getData()->getContent();
    const SoundData::Content& data = *content;
    const bool region = options.loopStart > 0.0F || options.loopEnd.has_value();
    if (!data.seekable && (region || options.startAt != 0.0F)) {
        throw std::invalid_argument("A live sound plays from where its source is, so its voice takes no start time and no loop region.");
    }

    if (region) {
        requireLoop(options, sound.getDuration(), data.sampleRate);
    }

    if (state->holdingPlays) {
        return state->nextVoice++;
    }

    std::unique_ptr<MixerState::Voice> voice = state->createVoice(options);
    voice->sound = sound;
    const VoiceId id = voice->id;

    if (data.openStream) {
        voice->readerSource = std::make_unique<ReaderSource>(data);
        if (region) {
            voice->readerSource->setLoopRegion(toFrame(options.loopStart, data.sampleRate), toFrame(options.loopEnd.value_or(sound.getDuration()), data.sampleRate));
        }

        // A voice that the limit of its sound refuses is gone, so only a voice that started gets its first fill.
        if (MixerState::Voice* started = state->start(std::move(voice), options)) {
            state->fill(*started);
        }

        return id;
    }

    voice->bufferSource = std::make_unique<BufferSource>(content);
    ma_data_source* source = voice->bufferSource->get();
    if (region) {
        ma_data_source_set_loop_point_in_pcm_frames(source, toFrame(options.loopStart, data.sampleRate), std::min<ma_uint64>(toFrame(options.loopEnd.value_or(sound.getDuration()), data.sampleRate), data.frames));
    }

    state->start(std::move(voice), options);
    return id;
}

// The voice takes the stream over from the voice that played it before, which reads silence from then on.
Mixer::VoiceId Mixer::play(const std::shared_ptr<platform::AudioStream>& stream, const PlayOptions& options) {
    if (!stream) {
        throw std::invalid_argument("Cannot play an empty audio stream.");
    }

    if (options.loop || options.startAt != 0.0F || options.pitchVariation != 0.0F || options.loopStart != 0.0F || options.loopEnd) {
        throw std::invalid_argument("A stream plays as its samples arrive, so its voice takes no loop, start time or pitch variation.");
    }

    requirePlayOptions(options);
    std::unique_ptr<MixerState::Voice> voice = state->createVoice(options);
    voice->stream = stream;
    voice->streamSource = std::make_unique<StreamSource>(*stream);

    // A stream has no sound whose limit could refuse its voice, and the voice claims the stream only once it started, so a play that throws leaves the stream with its voice.
    MixerState::Voice& started = *state->start(std::move(voice), options);
    started.streamSource->claim();
    return started.id;
}

void Mixer::setHoldingPlays(bool value) noexcept {
    state->holdingPlays = value;
}

bool Mixer::isHoldingPlays() const noexcept {
    return state->holdingPlays;
}

void Mixer::stop(VoiceId id, float fadeOutSeconds) {
    requireFade(fadeOutSeconds);
    MixerState::Voice* voice = state->findVoice(id);
    if (voice == nullptr) {
        return;
    }

    state->fadeOut(*voice, fadeOutSeconds);
}

void Mixer::setLimit(const Sound& sound, const Limit& limit) {
    if (!sound.isValid()) {
        throw std::invalid_argument("Cannot limit an empty sound.");
    }

    if (!(limit.cooldown >= 0.0F) || !std::isfinite(limit.cooldown)) {
        throw std::invalid_argument("The cooldown of a sound must be a finite number of seconds from 0.");
    }

    const SoundData* data = sound.getData().get();
    if (limit.voices == 0 && limit.cooldown == 0.0F) {
        state->limits.erase(data);
        return;
    }

    std::erase_if(state->limits, [](const auto& entry) { return entry.second.sound.expired(); });
    MixerState::Limited& limited = state->limits[data];
    limited.sound = sound.getData();
    limited.limit = limit;
}

std::optional<Mixer::Limit> Mixer::getLimit(const Sound& sound) const {
    if (!sound.isValid()) {
        return std::nullopt;
    }

    const MixerState::Limited* limited = state->findLimit(sound);
    return limited != nullptr ? std::optional(limited->limit) : std::nullopt;
}

void Mixer::setPaused(VoiceId id, bool paused) {
    if (MixerState::Voice* voice = state->findVoice(id)) {
        voice->setHold(MixerState::Voice::kVoiceHold, paused);
        state->refresh(*voice);
    }
}

bool Mixer::isPaused(VoiceId id) const {
    const MixerState::Voice* voice = state->findVoice(id);
    return voice != nullptr && (voice->holds & MixerState::Voice::kVoiceHold) != 0;
}

void Mixer::setVolume(VoiceId id, float volume) {
    requireFinite(volume, "volume");

    if (MixerState::Voice* voice = state->findVoice(id)) {
        voice->volume = volume;
        state->apply(*voice);
    }
}

float Mixer::getVolume(VoiceId id) const {
    const MixerState::Voice* voice = state->findVoice(id);
    return voice != nullptr ? voice->volume : 0.0F;
}

void Mixer::setPitch(VoiceId id, float pitch) {
    requirePitch(pitch);

    if (MixerState::Voice* voice = state->findVoice(id)) {
        voice->pitch = pitch;
        state->apply(*voice);
    }
}

float Mixer::getPitch(VoiceId id) const {
    const MixerState::Voice* voice = state->findVoice(id);
    return voice != nullptr ? voice->pitch : 0.0F;
}

void Mixer::seedVariation(std::uint64_t seed) noexcept {
    state->random.reseed(seed);
}

void Mixer::setPan(VoiceId id, float pan) {
    requireFinite(pan, "pan");

    if (MixerState::Voice* voice = state->findVoice(id)) {
        voice->pan = pan;
        state->apply(*voice);
    }
}

float Mixer::getPan(VoiceId id) const {
    const MixerState::Voice* voice = state->findVoice(id);
    return voice != nullptr ? voice->pan : 0.0F;
}

void Mixer::setLowFrequencySend(VoiceId id, float send) {
    requireShare(send, "low-frequency send");

    if (MixerState::Voice* voice = state->findVoice(id)) {
        voice->lowFrequencySend = send;
        state->apply(*voice);
    }
}

float Mixer::getLowFrequencySend(VoiceId id) const {
    const MixerState::Voice* voice = state->findVoice(id);
    return voice != nullptr ? voice->lowFrequencySend : 0.0F;
}

void Mixer::setOcclusion(VoiceId id, const Occlusion& value) {
    requireShare(value.direct, "direct occlusion");
    requireShare(value.reverb, "reverb occlusion");

    MixerState::Voice* voice = state->findVoice(id);
    if (voice == nullptr) {
        return;
    }

    if (!voice->emitter) {
        throw std::invalid_argument("Only a positional voice takes occlusion. Give the voice a position or an emitter first.");
    }

    voice->occlusion = value;
    state->place(*voice);
    state->apply(*voice);
    state->applySends(*voice);
}

Mixer::Occlusion Mixer::getOcclusion(VoiceId id) const noexcept {
    const MixerState::Voice* voice = state->findVoice(id);
    return voice != nullptr ? voice->occlusion : Occlusion{};
}

void Mixer::setSend(VoiceId id, BusId bus, float level) {
    requireShare(level, "send level");
    MixerState::Bus& target = state->getBus(bus);

    MixerState::Voice* voice = state->findVoice(id);
    if (voice == nullptr) {
        return;
    }

    if (&target == voice->home) {
        throw std::invalid_argument("A voice sends to a bus other than its own.");
    }

    const auto found = std::ranges::find(voice->sends, &target, &MixerState::Voice::Send::bus);
    const bool routed = (found != voice->sends.end() && found->level > 0.0F) != (level > 0.0F);
    if (found != voice->sends.end()) {
        found->level = level;
    } else if (level > 0.0F) {
        voice->sends.push_back({&target, level});
    }

    std::erase_if(voice->sends, [](const MixerState::Voice::Send& send) { return send.level <= 0.0F; });
    if (routed) {
        state->route(*voice);
    } else {
        state->applySends(*voice);
    }
}

float Mixer::getSend(VoiceId id, BusId bus) const {
    const MixerState::Bus& target = state->getBus(bus);
    const MixerState::Voice* voice = state->findVoice(id);
    if (voice == nullptr) {
        return 0.0F;
    }

    const auto found = std::ranges::find(voice->sends, &target, &MixerState::Voice::Send::bus);
    return found != voice->sends.end() ? found->level : 0.0F;
}

// A voice that a zone routes keeps the bus of the zone and takes its new home bus once it leaves the zone.
void Mixer::setVoiceBus(VoiceId id, BusId bus) {
    MixerState::Bus& target = state->getBus(bus);
    MixerState::Voice* voice = state->findVoice(id);
    if (voice == nullptr) {
        return;
    }

    std::erase_if(voice->sends, [&target](const MixerState::Voice::Send& send) { return send.bus == &target; });
    const bool routed = voice->bus == voice->home;
    voice->home = &target;
    if (routed) {
        voice->bus = &target;
    }

    state->route(*voice);
    state->refresh(*voice);
}

std::optional<Mixer::BusId> Mixer::getVoiceBus(VoiceId id) const noexcept {
    const MixerState::Voice* voice = state->findVoice(id);
    if (voice == nullptr) {
        return std::nullopt;
    }

    return voice->bus->id;
}

void Mixer::requireZone(const Zone& zone) const {
    requirePosition(zone.center);
    requireShare(zone.send, "zone send");
    const bool sized = zone.shape == Zone::Shape::Box ? zone.halfExtents.x > 0.0F && zone.halfExtents.y > 0.0F && zone.halfExtents.z > 0.0F && std::isfinite(zone.halfExtents.x) && std::isfinite(zone.halfExtents.y) && std::isfinite(zone.halfExtents.z) : zone.radius > 0.0F && std::isfinite(zone.radius);
    if (!sized) {
        throw std::invalid_argument("An audio zone needs a box with half extents above 0 or a sphere with a radius above 0.");
    }

    if (!(zone.blend >= 0.0F) || !std::isfinite(zone.blend) || !std::isfinite(zone.rotation.x) || !std::isfinite(zone.rotation.y) || !std::isfinite(zone.rotation.z) || !std::isfinite(zone.rotation.w) || zone.rotation.getLengthSquared() <= 0.0F) {
        throw std::invalid_argument("An audio zone needs a finite blend of 0 or more and a finite rotation.");
    }

    if (!zone.bus && !zone.reverbBus) {
        throw std::invalid_argument("An audio zone needs a bus to route its voices to, a reverb bus to send them to, or both.");
    }

    for (const std::optional<BusId>& bus : {zone.bus, zone.reverbBus}) {
        if (bus) {
            static_cast<void>(state->getBus(*bus));
        }
    }
}

// The zone keeps its rotation as a unit quaternion, whose inverse its depth turns points by.
Mixer::ZoneId Mixer::addZone(const Zone& zone) {
    requireZone(zone);
    Zone kept = zone;
    kept.rotation = zone.rotation.getNormalized();
    const ZoneId id = state->nextZone++;
    state->zones.push_back({id, kept});
    return id;
}

void Mixer::setZone(ZoneId id, const Zone& zone) {
    requireZone(zone);
    const auto found = std::ranges::find(state->zones, id, &MixerState::ZoneEntry::id);
    if (found == state->zones.end()) {
        throw std::invalid_argument("The audio zone " + std::to_string(id) + " was removed or never added.");
    }

    found->zone = zone;
    found->zone.rotation = zone.rotation.getNormalized();
}

void Mixer::removeZone(ZoneId id) {
    std::erase_if(state->zones, [id](const MixerState::ZoneEntry& entry) { return entry.id == id; });
}

std::optional<Mixer::Zone> Mixer::getZone(ZoneId id) const {
    const auto found = std::ranges::find(state->zones, id, &MixerState::ZoneEntry::id);
    return found != state->zones.end() ? std::optional(found->zone) : std::nullopt;
}

// A box measures from the faces that the point lies inside of, and a point outside lies at a negative depth.
float Mixer::Zone::getDepth(math::Vec3 point) const noexcept {
    const math::Vec3 offset = point - center;
    if (shape == Shape::Sphere) {
        return radius - offset.getLength();
    }

    const math::Quat inverse{-rotation.x, -rotation.y, -rotation.z, rotation.w};
    const math::Vec3 local = inverse.rotate(offset);
    const float depthX = halfExtents.x - std::abs(local.x);
    const float depthY = halfExtents.y - std::abs(local.y);
    const float depthZ = halfExtents.z - std::abs(local.z);
    return std::min({depthX, depthY, depthZ});
}

void Mixer::setPosition(VoiceId id, math::Vec2 position) {
    moveEmitter(id, Emitter::Space::Plane, {position.x, position.y, 0.0F});
}

void Mixer::setPosition(VoiceId id, math::Vec3 position) {
    moveEmitter(id, Emitter::Space::World, position);
}

void Mixer::moveEmitter(VoiceId id, Emitter::Space space, math::Vec3 position) {
    requirePosition(position);
    MixerState::Voice* voice = state->findVoice(id);
    if (voice == nullptr) {
        return;
    }

    Emitter emitter = voice->emitter.value_or(Emitter{});
    emitter.space = space;
    emitter.position = position;
    state->setEmitter(*voice, emitter);
}

void Mixer::setEmitter(VoiceId id, const Emitter& value) {
    requireEmitter(value);

    if (MixerState::Voice* voice = state->findVoice(id)) {
        state->setEmitter(*voice, value);
    }
}

std::optional<Emitter> Mixer::getEmitter(VoiceId id) const {
    const MixerState::Voice* voice = state->findVoice(id);
    return voice != nullptr ? voice->emitter : std::nullopt;
}

void Mixer::readEmitters(std::vector<Emitter>& emitters) const {
    emitters.clear();
    for (const std::unique_ptr<MixerState::Voice>& voice : state->voices) {
        if (voice->emitter) {
            emitters.push_back(*voice->emitter);
        }
    }
}

std::optional<Spatializer::Mix> Mixer::getSpatialMix(VoiceId id) const {
    const MixerState::Voice* voice = state->findVoice(id);
    return voice != nullptr && voice->emitter ? std::optional(voice->spatial) : std::nullopt;
}

void Mixer::setPanningModel(VoiceId id, PanningModel model) {
    if (MixerState::Voice* voice = state->findVoice(id)) {
        voice->panningModel = model;
        state->apply(*voice);
    }
}

Mixer::PanningModel Mixer::getPanningModel(VoiceId id) const {
    const MixerState::Voice* voice = state->findVoice(id);
    return voice != nullptr ? voice->panningModel : PanningModel::Inherit;
}

core::ProcessMode Mixer::getProcessMode(VoiceId id) const {
    const MixerState::Voice* voice = state->findVoice(id);
    return voice != nullptr ? voice->processMode : core::ProcessMode::Inherit;
}

bool Mixer::isActive(VoiceId id) const {
    const MixerState::Voice* voice = state->findVoice(id);
    return voice != nullptr && !voice->stopped && (ma_sound_is_playing(&voice->handle) == MA_TRUE || voice->isHeld());
}

// A live stream plays for days, so the seconds come from its count of frames in 64 bits.
double Mixer::getTime(VoiceId id) const {
    const MixerState::Voice* voice = state->findVoice(id);
    if (voice == nullptr) {
        return 0.0;
    }

    ma_uint64 frames = 0;
    ma_uint32 sampleRate = 0;
    const bool known = ma_sound_get_cursor_in_pcm_frames(&voice->handle, &frames) == MA_SUCCESS && ma_sound_get_data_format(&voice->handle, nullptr, nullptr, &sampleRate, nullptr, 0) == MA_SUCCESS;
    return known && sampleRate > 0 ? static_cast<double>(frames) / static_cast<double>(sampleRate) : 0.0;
}

void Mixer::setTime(VoiceId id, float seconds) {
    requireFinite(seconds, "time");
    MixerState::Voice* voice = state->findVoice(id);
    if (voice == nullptr) {
        return;
    }

    if (voice->stream) {
        throw std::invalid_argument("The voice of a live audio stream cannot move to another time.");
    }

    if (!voice->sound.isSeekable()) {
        throw std::invalid_argument("The voice of a live sound cannot move to another time, since its source plays only forward.");
    }

    // The length comes from the sound, because asking the decoder of a streamed voice would seek it while the audio thread reads it.
    const float length = voice->sound.getDuration();
    ma_sound_seek_to_second(&voice->handle, std::max(0.0F, length > 0.0F ? std::min(seconds, length) : seconds));
}

void Mixer::stopAll(float fadeOutSeconds) {
    requireFade(fadeOutSeconds);

    for (const std::unique_ptr<MixerState::Voice>& voice : state->voices) {
        stop(voice->id, fadeOutSeconds);
    }
}

std::size_t Mixer::getVoiceCount() const noexcept {
    return state->voices.size();
}

bool Mixer::isPlaying() const noexcept {
    return std::ranges::any_of(state->voices, [](const std::unique_ptr<MixerState::Voice>& voice) { return ma_sound_is_playing(&voice->handle) == MA_TRUE; });
}

void Mixer::pauseAll(PauseReason reason) {
    const std::uint8_t hold = MixerState::toHold(reason);
    for (const std::unique_ptr<MixerState::Voice>& voice : state->voices) {
        voice->setHold(hold, true);
        state->refresh(*voice);
    }
}

void Mixer::resumeAll(PauseReason reason) {
    const std::uint8_t hold = MixerState::toHold(reason);
    for (const std::unique_ptr<MixerState::Voice>& voice : state->voices) {
        voice->setHold(hold, false);
        state->refresh(*voice);
    }
}

void Mixer::addEffect(VoiceId id, std::shared_ptr<Effect> effect) {
    if (MixerState::Voice* voice = state->findVoice(id)) {
        state->getEffects(*voice).add(std::move(effect));
    }
}

void Mixer::removeEffect(VoiceId id, const Effect& effect) {
    if (MixerState::Voice* voice = state->findVoice(id); voice != nullptr && voice->effects) {
        voice->effects->remove(effect);
    }
}

std::vector<std::shared_ptr<Effect>> Mixer::getEffects(VoiceId id) const {
    const MixerState::Voice* voice = state->findVoice(id);
    return voice != nullptr && voice->effects ? voice->effects->getEffects() : std::vector<std::shared_ptr<Effect>>{};
}

void Mixer::addBusEffect(BusId bus, std::shared_ptr<Effect> effect) {
    state->getBus(bus).effects->add(std::move(effect));
}

void Mixer::removeBusEffect(BusId bus, const Effect& effect) {
    state->getBus(bus).effects->remove(effect);
}

std::vector<std::shared_ptr<Effect>> Mixer::getBusEffects(BusId bus) const {
    return state->getBus(bus).effects->getEffects();
}

Mixer::VoiceId Mixer::playMusic(const Sound& sound, const MusicOptions& options) {
    // Asking for the track that is already playing keeps it going instead of restarting it.
    if (sound.isValid() && getMusic() == sound) {
        setVolume(state->musicVoice, options.volume);
        return state->musicVoice;
    }

    // The next track starts before the current one fades out, so a track that cannot play or that its limit refuses leaves the current one playing.
    const VoiceId track = play(sound, {.bus = options.bus, .volume = options.volume, .loop = options.loop, .fadeIn = options.fade, .startAt = options.startAt, .loopStart = options.loopStart, .loopEnd = options.loopEnd});
    MixerState::Voice* voice = state->findVoice(track);
    if (voice == nullptr) {
        return track;
    }

    voice->music = true;
    stop(state->musicVoice, options.fade);
    state->musicVoice = track;
    return track;
}

void Mixer::stopMusic(float fadeOutSeconds) {
    stop(state->musicVoice, fadeOutSeconds);
    state->musicVoice = 0;
}

Sound Mixer::getMusic() const {
    return isActive(state->musicVoice) ? state->findVoice(state->musicVoice)->sound : Sound{};
}

Mixer::BusId Mixer::addBus(const std::string& name) {
    return addBus(name, {});
}

Mixer::BusId Mixer::addBus(const std::string& name, const BusOptions& options) {
    const MixerState::Bus* const previous = state->findBus(name);
    if (name.empty() || (previous != nullptr && !previous->owner.isRetiring())) {
        throw std::invalid_argument("An audio bus needs a non-empty name that no other bus uses, not \"" + name + "\".");
    }

    if (options.owner.isEnded()) {
        throw std::invalid_argument("The owner of the audio bus \"" + name + "\" already ended, so the mixer cannot add it.");
    }

    MixerState::Bus& bus = state->addBus(name, &state->getBus(options.parent.value_or(kMaster)), previous);
    const BusId id = bus.id;
    bus.owner = options.owner;
    bus.ending = options.owner.onEnd([kept = state.get(), id] { kept->removeBus(kept->getBus(id)); });
    if (previous == nullptr) {
        busAdded.emit(id);
    }

    return id;
}

void Mixer::removeBus(BusId id) {
    const MixerState::Bus& bus = state->getBus(id);
    if (id.value <= kAmbience.value) {
        throw std::invalid_argument("Every mixer keeps the audio bus \"" + bus.name + "\". Remove only a bus that the app added.");
    }

    state->removeBus(bus);
}

std::optional<Mixer::BusId> Mixer::findBus(std::string_view name) const {
    const MixerState::Bus* const bus = state->findBus(name);
    return bus != nullptr ? std::optional(bus->id) : std::nullopt;
}

bool Mixer::hasBus(BusId bus) const noexcept {
    return state->findBus(bus) != nullptr;
}

const std::string& Mixer::getBusName(BusId bus) const {
    return state->getBus(bus).name;
}

void Mixer::setBusVolume(BusId id, float volume, float fadeSeconds) {
    requireFinite(volume, "bus volume");
    requireFade(fadeSeconds);
    MixerState::Bus& bus = state->getBus(id);
    bus.volume = std::max(0.0F, volume);
    bus.fader->fadeTo(state->getFaderVolume(bus), fadeSeconds);
    state->stayAwake(fadeSeconds);
}

float Mixer::getBusVolume(BusId bus) const {
    return state->getBus(bus).volume;
}

void Mixer::setBusSession(BusId bus, BusSession value) {
    state->getBus(bus).session = value;
}

Mixer::BusSession Mixer::getBusSession(BusId bus) const {
    return state->getBus(bus).session;
}

bool Mixer::isHoldingSession() const noexcept {
    return std::ranges::any_of(state->voices, [](const std::unique_ptr<MixerState::Voice>& voice) { return MixerState::holdsSession(*voice->home) && ma_sound_is_playing(&voice->handle) == MA_TRUE; });
}

void Mixer::setYield(Session::Yield value) {
    const Session::Yield previous = std::exchange(state->yield, value);
    if (previous == value) {
        return;
    }

    MixerState::Bus& master = state->getBus(kMaster);
    master.fader->fadeTo(state->getFaderVolume(master), kDuckSeconds);
    state->stayAwake(kDuckSeconds);
    const bool paused = value == Session::Yield::Pause;
    if (paused == (previous == Session::Yield::Pause)) {
        return;
    }

    for (const std::unique_ptr<MixerState::Voice>& voice : state->voices) {
        voice->setHold(MixerState::Voice::kSessionHold, paused);
        state->refresh(*voice);
    }
}

Session::Yield Mixer::getYield() const noexcept {
    return state->yield;
}

void Mixer::setVoiceOutput(bool value) {
    state->output.setVoice(value);
}

bool Mixer::isVoiceOutput() const noexcept {
    return state->output.isVoice();
}

void Mixer::setBusMuted(BusId id, bool muted) {
    MixerState::Bus& bus = state->getBus(id);
    bus.muted = muted;
    bus.fader->setMuted(muted);
    state->stayAwake(0.0F);
}

bool Mixer::isBusMuted(BusId bus) const {
    return state->getBus(bus).muted;
}

void Mixer::setOutputMuted(bool value) {
    state->outputMuted = value;
    ma_engine_set_volume(&state->engine, value ? 0.0F : 1.0F);
}

bool Mixer::isOutputMuted() const noexcept {
    return state->outputMuted;
}

void Mixer::setBusProcessMode(BusId bus, core::ProcessMode mode) {
    state->getBus(bus).processMode = mode;
    state->refreshAll();
}

core::ProcessMode Mixer::getBusProcessMode(BusId bus) const {
    return state->getBus(bus).processMode;
}

void Mixer::setBusPanningModel(BusId bus, PanningModel model) {
    state->getBus(bus).panningModel = model;
    state->placeAll();
}

Mixer::PanningModel Mixer::getBusPanningModel(BusId bus) const {
    return state->getBus(bus).panningModel;
}

void Mixer::setHeadphones(Headphones value) {
    state->headphones = value;
    state->placeAll();
}

Mixer::Headphones Mixer::getHeadphones() const noexcept {
    return state->headphones;
}

void Mixer::setHrtfSet(std::shared_ptr<const HrtfSet> value) {
    if (value && value->getSampleRate() != getSampleRate()) {
        throw std::invalid_argument("The responses of a head must have the sample rate of the audio, " + std::to_string(getSampleRate()) + " hertz, not " + std::to_string(value->getSampleRate()) + ".");
    }

    state->hrtfSet = std::move(value);
}

const std::shared_ptr<const HrtfSet>& Mixer::getHrtfSet() const noexcept {
    return state->hrtfSet;
}

std::vector<Mixer::BusId> Mixer::getBuses() const {
    std::vector<BusId> ids(state->buses.size());
    for (std::size_t index = 0; index < ids.size(); ++index) {
        ids[index] = state->buses[index]->id;
    }

    return ids;
}

void Mixer::readBusStats(std::vector<BusStats>& stats) const {
    stats.resize(state->buses.size());
    for (std::size_t index = 0; index < stats.size(); ++index) {
        const std::unique_ptr<MixerState::Bus>& bus = state->buses[index];
        BusStats& entry = stats[index];
        entry.bus = bus->id;
        entry.name = bus->name;
        entry.voices = 0;
        entry.playing = 0;
        entry.paused = 0;
        entry.processing = core::FrameClock::canProcess(state->resolveMode(*bus), state->processPaused);
        for (const std::unique_ptr<MixerState::Voice>& voice : state->voices) {
            if (voice->bus != bus.get()) {
                continue;
            }

            ++entry.voices;

            if (!voice->stopped && voice->isHeld()) {
                ++entry.paused;
            } else if (ma_sound_is_playing(&voice->handle) == MA_TRUE) {
                ++entry.playing;
            }
        }
    }
}

void Mixer::setProcessPaused(bool value) {
    if (state->processPaused == value) {
        return;
    }

    state->processPaused = value;
    state->refreshAll();
}

bool Mixer::isProcessPaused() const noexcept {
    return state->processPaused;
}

// The right of the listener is the cross product of its forward and its up, along which the voices pan.
void Mixer::setListener(const Listener& value) {
    const math::Vec3 right = math::Vec3::cross(value.forward, value.up);
    const bool finite = value.position.isFinite() && value.velocity.isFinite() && value.forward.isFinite() && value.up.isFinite();
    if (!finite || right.isZero() || !right.isFinite()) {
        throw std::invalid_argument("The listener of audio needs a finite position and velocity, and a forward and an up that are finite, not zero and not along each other.");
    }

    state->listener = value;
    state->placeAll();
}

const Listener& Mixer::getListener() const noexcept {
    return state->listener;
}

void Mixer::shiftOrigin(const math::DVec3& offset) {
    if (!offset.isFinite()) {
        throw std::invalid_argument("The offset of the origin of the audio must be a vector of three finite numbers.");
    }

    state->shiftOrigin(offset);
}

void Mixer::setSpatialization(Emitter::Space space, const Spatialization& value) {
    for (const float setting : {value.rolloff, value.panDistance, value.doppler, value.speedOfSound, value.airAbsorption}) {
        requireFinite(setting, "spatialization setting");
    }

    if (value.rolloff < 0.0F || value.doppler < 0.0F || value.airAbsorption < 0.0F) {
        throw std::invalid_argument("The audio rolloff, Doppler factor and air absorption cannot be negative.");
    }

    requireFalloff({.model = value.model, .minDistance = value.minDistance, .maxDistance = value.maxDistance, .rolloff = value.rolloff});

    if (value.panDistance <= 0.0F || value.speedOfSound <= 0.0F) {
        throw std::invalid_argument("The audio pan distance and speed of sound must be positive.");
    }

    state->getSpatialization(space) = value;
    state->placeAll();
}

const Spatialization& Mixer::getSpatialization(Emitter::Space space) const noexcept {
    return state->getSpatialization(space);
}

void Mixer::setSpatializer(std::shared_ptr<Spatializer> value) {
    if (!value) {
        throw std::invalid_argument("The audio mixer needs a spatializer.");
    }

    state->spatializer = std::move(value);
    state->placeAll();
}

const std::shared_ptr<Spatializer>& Mixer::getSpatializer() const noexcept {
    return state->spatializer;
}

void Mixer::suspendOutput() {
    state->output.suspend();
}

void Mixer::resumeOutput() {
    state->output.resume();
}

void Mixer::reportDeviceEvent(DeviceEvent event) {
    state->output.report(event);
}

void Mixer::beginInterruption() {
    if (isInterrupted()) {
        return;
    }

    state->output.interrupt();
    pauseAll(PauseReason::Interruption);
}

void Mixer::endInterruption() {
    const bool interrupted = isInterrupted();
    state->output.endInterruption();

    if (interrupted) {
        resumeAll(PauseReason::Interruption);
    }
}

void Mixer::restartOutput() {
    state->output.restart();
}

bool Mixer::isInterrupted() const noexcept {
    return state->output.isInterrupted();
}

void Mixer::update(float deltaSeconds) {
    // A device that opened starts playing, once the mix plays in the layout that it reports when the mix follows it, and device events go out first, so the listeners that pause or resume the mixer act before the voices refresh. A listener that fails keeps neither the other events nor the voices from their update, and its failure comes out last.
    state->output.update(deltaSeconds);
    if (const std::optional<ChannelLayout> reported = state->output.getReportedLayout(); reported && *reported != state->layout) {
        state->relayout(*reported);
    }

    state->clock += static_cast<double>(std::max(deltaSeconds, 0.0F));
    core::FailureList failures;
    for (const DeviceEvent event : state->output.takeEvents()) {
        if (event == DeviceEvent::RouteChanged) {
            state->output.followRoute();
        }

        try {
            deviceEventReceived.emit(event);
        } catch (...) {
            failures.add(std::current_exception());
        }
    }

    state->advance(deltaSeconds);
    state->taps.collect();
    for (const std::unique_ptr<MixerState::Bus>& bus : state->buses) {
        state->followTaps(*bus);
    }

    state->bufferingChanges.clear();
    state->releaseFinished();
    state->followBuffering();
    state->spatialize(deltaSeconds);

    for (const std::unique_ptr<MixerState::Voice>& voice : state->voices) {
        state->fill(*voice);
    }

    // The listeners hear the changes of buffering once the voices are up to date, from storage that the next update reuses, so a listener that plays or stops a voice changes no list that this loop reads.
    for (const AudioBuffering& change : state->bufferingChanges) {
        try {
            bufferingChanged.emit(change);
        } catch (...) {
            failures.add(std::current_exception());
        }
    }

    for (const AudioPlaybackFailed& failure : std::exchange(state->playbackFailures, {})) {
        core::Log::warning("A streamed sound ended early, since its file could not be read. {}", failure.message);
        try {
            playbackFailed.emit(failure);
        } catch (...) {
            failures.add(std::current_exception());
        }
    }

    failures.raise();
}

std::uint32_t Mixer::getSampleRate() const noexcept {
    return ma_engine_get_sample_rate(&state->engine);
}

std::uint32_t Mixer::getChannels() const noexcept {
    return state->layout.getChannels();
}

const ChannelLayout& Mixer::getLayout() const noexcept {
    return state->layout;
}

bool Mixer::hasDevice() const noexcept {
    return state->output.hasDevice();
}

bool Mixer::isOutputAvailable() const noexcept {
    return state->output.isAvailable();
}

bool Mixer::isOutputOpening() const noexcept {
    return state->output.isOpening();
}

Mixer::OutputState Mixer::getOutputState() const noexcept {
    const Device& output = state->output;
    if (!output.hasDevice() || !output.isAvailable() || output.isOpening()) {
        return OutputState::Unavailable;
    }

    if (output.isSuspended()) {
        return OutputState::Suspended;
    }

    return output.isLocked() ? OutputState::Locked : OutputState::Running;
}

std::string_view Mixer::outputStateName(OutputState value) noexcept {
    return core::EnumNames<OutputState>::name(value);
}

float Mixer::getOutputLatency() const noexcept {
    return state->output.getLatency();
}

void Mixer::render(std::span<float> samples) {
    if (state->output.isSelfRendering()) {
        throw std::logic_error("A mixer with a device or one that keeps time renders on its own.");
    }

    if (state->output.isAdvancing()) {
        const ma_uint64 frames = samples.size() / getChannels();
        ma_engine_read_pcm_frames(&state->engine, samples.data(), frames, nullptr);
        state->taps.deliver(kMaster, samples.data(), frames);
    }

    if (!state->output.isRunning()) {
        std::ranges::fill(samples, 0.0F);
    }
}

std::shared_ptr<Tap> Mixer::openTap(std::size_t capacityFrames) {
    return openTap(capacityFrames, kMaster);
}

std::shared_ptr<Tap> Mixer::openTap(std::size_t capacityFrames, BusId bus) {
    MixerState::Bus& heard = state->getBus(bus);
    std::shared_ptr<Tap> tap = state->taps.open(bus, getSampleRate(), getChannels(), capacityFrames);
    state->followTaps(heard);
    return tap;
}

} // namespace haylen::audio
