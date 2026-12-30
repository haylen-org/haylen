#include "audio/MixerState.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "audio/VoiceResampler.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/JobSystem.hpp"

namespace haylen::audio {

// The level reads the sound, so the mix lets the effects go first.
MixerState::Voice::~Voice() {
    effects.reset();
    if (handleReady) {
        ma_sound_uninit(&handle);
    }
}

ma_data_source* MixerState::Voice::getSource() const noexcept {
    if (bufferSource) {
        return bufferSource->get();
    }

    return readerSource ? readerSource->get() : streamSource->get();
}

MixerState::~MixerState() {
    output.stop();
    voices.clear();
    tails.clear();

    for (auto bus = buses.rbegin(); bus != buses.rend(); ++bus) {
        (*bus)->ending.disconnect();
        (*bus)->effects.reset();
        (*bus)->tap.reset();
        ma_sound_group_uninit(&(*bus)->group);
    }

    if (engineReady) {
        ma_engine_uninit(&engine);
    }
}

std::uint32_t MixerState::toFrames(float seconds) const {
    return static_cast<std::uint32_t>(std::max(0.0F, seconds) * static_cast<float>(ma_engine_get_sample_rate(&engine)));
}

std::uint8_t MixerState::toHold(Mixer::PauseReason reason) noexcept {
    return reason == Mixer::PauseReason::App ? Voice::kAppHold : Voice::kInterruptionHold;
}

MixerState::Bus* MixerState::findBus(Mixer::BusId id) const noexcept {
    const auto found = std::ranges::find_if(buses, [id](const std::unique_ptr<Bus>& bus) { return bus->id == id; });
    return found == buses.end() ? nullptr : found->get();
}

MixerState::Bus& MixerState::getBus(Mixer::BusId id) const {
    Bus* const bus = findBus(id);
    if (bus == nullptr) {
        throw std::invalid_argument("The audio bus " + std::to_string(id.value) + " does not exist in this mixer.");
    }

    return *bus;
}

MixerState::Bus* MixerState::findBus(std::string_view name) const noexcept {
    const auto found = std::find_if(buses.rbegin(), buses.rend(), [name](const std::unique_ptr<Bus>& bus) { return bus->name == name; });
    return found == buses.rend() ? nullptr : found->get();
}

bool MixerState::isUnder(const Bus& bus, const Bus& other) noexcept {
    for (const Bus* above = bus.parent; above != nullptr; above = above->parent) {
        if (above == &other) {
            return true;
        }
    }

    return false;
}

MixerState::Voice* MixerState::findVoice(Mixer::VoiceId id) const noexcept {
    const auto found = std::find_if(voices.begin(), voices.end(), [id](const std::unique_ptr<Voice>& voice) { return voice->id == id; });
    return found == voices.end() ? nullptr : found->get();
}

void MixerState::startEngine(std::uint32_t sampleRate) {
    ma_engine_config config = ma_engine_config_init();
    config.noDevice = MA_TRUE;
    config.noAutoStart = MA_TRUE;
    config.channels = layout.getChannels();
    config.sampleRate = sampleRate;
    config.monoExpansionMode = ma_mono_expansion_mode_stereo_only;
    config.pitchResampling = VoiceResampler::configure();
    if (ma_engine_init(&config, &engine) != MA_SUCCESS) {
        throw std::runtime_error("The audio engine could not be started.");
    }

    engineReady = true;
    ma_engine_set_volume(&engine, outputMuted ? 0.0F : 1.0F);
}

// The sources of the voices keep their cursors, so every voice goes on where it was. The graph goes from the voices up to the engine and comes back from the engine down to the voices, with the effects of each voice and bus, while the output reads nothing.
void MixerState::relayout(const ChannelLayout& value) {
    output.stop();
    taps.closeAll();
    tails.clear();
    std::erase_if(voices, [](const std::unique_ptr<Voice>& voice) { return voice->stopped; });

    std::vector<std::vector<std::shared_ptr<Effect>>> voiceEffects;
    std::vector<bool> looping;
    for (const std::unique_ptr<Voice>& voice : voices) {
        voiceEffects.push_back(voice->effects ? voice->effects->release() : std::vector<std::shared_ptr<Effect>>{});
        looping.push_back(ma_sound_is_looping(&voice->handle) == MA_TRUE);
        voice->effects.reset();
        voice->splitter.reset();
        voice->level = nullptr;
        voice->highShelf = nullptr;
        voice->panner = nullptr;
        voice->binaural = nullptr;
        ma_sound_uninit(&voice->handle);
        voice->handleReady = false;
    }

    std::vector<std::vector<std::shared_ptr<Effect>>> busEffects(buses.size());
    for (std::size_t index = buses.size(); index > 0; --index) {
        Bus& bus = *buses[index - 1];
        busEffects[index - 1] = bus.effects->release();
        bus.fader = nullptr;
        bus.effects.reset();
        bus.tap.reset();
        ma_sound_group_uninit(&bus.group);
    }

    const std::uint32_t sampleRate = ma_engine_get_sample_rate(&engine);
    ma_engine_uninit(&engine);
    engineReady = false;
    layout = value;
    startEngine(sampleRate);

    for (std::size_t index = 0; index < buses.size(); ++index) {
        Bus& bus = *buses[index];
        connect(bus);
        for (std::shared_ptr<Effect>& effect : busEffects[index]) {
            bus.effects->add(std::move(effect));
        }
    }

    for (std::size_t index = 0; index < voices.size(); ++index) {
        Voice& voice = *voices[index];
        connect(voice, Mixer::kDeclickSeconds);
        ma_sound_set_looping(&voice.handle, looping[index] ? MA_TRUE : MA_FALSE);
        for (std::shared_ptr<Effect>& effect : voiceEffects[index]) {
            getEffects(voice).add(std::move(effect));
        }

        voice.started = false;
        route(voice);
        apply(voice);
        refresh(voice);
    }

    output.start(engine, taps);
}

MixerState::Bus& MixerState::addBus(const std::string& name, Bus* parent, const Bus* previous) {
    auto created = std::make_unique<Bus>();
    created->id = {nextBus};
    created->name = name;
    created->parent = parent;
    if (previous != nullptr) {
        created->volume = previous->volume;
        created->muted = previous->muted;
    }

    connect(*created);
    buses.push_back(std::move(created));
    ++nextBus;
    return *buses.back();
}

// The bus leaves the list first, so the name finds its successor, which takes its place unless it plays through the bus itself.
void MixerState::removeBus(const Bus& bus) {
    const auto place = std::ranges::find_if(buses, [&bus](const std::unique_ptr<Bus>& entry) { return entry.get() == &bus; });
    const std::unique_ptr<Bus> leaving = std::move(*place);
    buses.erase(place);
    leaving->ending.disconnect();

    Bus* const named = findBus(leaving->name);
    Bus* const successor = named != nullptr && !isUnder(*named, *leaving) ? named : nullptr;
    Bus& target = successor != nullptr ? *successor : *leaving->parent;
    for (const std::unique_ptr<Bus>& other : buses) {
        if (other->parent == leaving.get()) {
            other->parent = &target;
            feedParent(*other);
        }
    }

    // The successor is newer than the buses that it takes, which move behind it.
    if (successor != nullptr) {
        static_cast<void>(std::ranges::stable_partition(buses, [successor](const std::unique_ptr<Bus>& other) { return !isUnder(*other, *successor); }));
    }

    const std::optional<Mixer::BusId> replacement = successor != nullptr ? std::optional(successor->id) : std::nullopt;
    for (ZoneEntry& entry : zones) {
        entry.zone.bus = entry.zone.bus == leaving->id ? replacement : entry.zone.bus;
        entry.zone.reverbBus = entry.zone.reverbBus == leaving->id ? replacement : entry.zone.reverbBus;
    }

    for (const std::unique_ptr<Voice>& voice : voices) {
        leaveBus(*voice, *leaving, target, successor);
    }

    for (Tail& tail : tails) {
        if (tail.effects->getDestination() == &leaving->group) {
            tail.effects->setDestination(&target.group);
        }
    }

    taps.closeBus(leaving->id);
    leaving->effects.reset();
    leaving->tap.reset();
    ma_sound_group_uninit(&leaving->group);
}

// A voice that a zone routed to the bus goes back to its home bus, since the zone lost the bus too.
void MixerState::leaveBus(Voice& voice, const Bus& bus, Bus& target, Bus* successor) {
    const auto sending = std::ranges::find(voice.sends, &bus, &Voice::Send::bus);
    if (voice.home != &bus && voice.bus != &bus && voice.zoneSend.bus != &bus && sending == voice.sends.end()) {
        return;
    }

    if (voice.home == &bus) {
        voice.home = &target;
    }

    if (voice.bus == &bus) {
        voice.bus = successor != nullptr ? successor : voice.home;
    }

    if (sending != voice.sends.end()) {
        const bool sent = std::ranges::find(voice.sends, successor, &Voice::Send::bus) != voice.sends.end();
        sending->bus = sent ? nullptr : successor;
    }

    if (voice.zoneSend.bus == &bus) {
        voice.zoneSend = successor != nullptr ? Voice::Send{successor, voice.zoneSend.level} : Voice::Send{};
    }

    // A voice never sends to its own bus, so a send to the bus that is its home now goes.
    std::erase_if(voice.sends, [&voice](const Voice::Send& send) { return send.bus == nullptr || send.bus == voice.home; });
    route(voice);
    refresh(voice);
}

void MixerState::connect(Bus& bus) {
    if (ma_sound_group_init(&engine, MA_SOUND_FLAG_NO_PITCH | MA_SOUND_FLAG_NO_SPATIALIZATION, bus.parent != nullptr ? &bus.parent->group : nullptr, &bus.group) != MA_SUCCESS) {
        throw std::runtime_error("The audio bus \"" + bus.name + "\" could not be created.");
    }

    bus.effects = std::make_unique<EffectChain>(engine, &bus.group, bus.parent != nullptr ? &bus.parent->group : ma_engine_get_endpoint(&engine));
    auto fader = std::make_shared<Fader>(getFaderVolume(bus), bus.muted);
    bus.fader = fader.get();
    bus.effects->addLeading(std::move(fader));
}

void MixerState::feedParent(Bus& bus) {
    ma_node* const above = bus.parent != nullptr ? static_cast<ma_node*>(&bus.parent->group) : ma_engine_get_endpoint(&engine);
    if (bus.tap) {
        bus.tap->setDestination(above);
        bus.effects->setDestination(bus.tap->getNode());
        return;
    }

    bus.effects->setDestination(above);
}

void MixerState::followTaps(Bus& bus) {
    const bool heard = bus.parent != nullptr && taps.hears(bus.id);
    if (heard == (bus.tap != nullptr)) {
        return;
    }

    if (heard) {
        bus.tap = std::make_unique<BusTap>(*ma_engine_get_node_graph(&engine), taps, bus.id, ma_engine_get_channels(&engine));
        feedParent(bus);
        return;
    }

    // The bus feeds the one above it again before its node goes.
    const std::unique_ptr<BusTap> leaving = std::move(bus.tap);
    feedParent(bus);
}

float MixerState::getFaderVolume(const Bus& bus) const noexcept {
    const bool ducked = bus.parent == nullptr && yield == Session::Yield::Duck;
    return ducked ? bus.volume * Mixer::kDuckVolume : bus.volume;
}

bool MixerState::holdsSession(const Bus& bus) noexcept {
    for (const Bus* current = &bus; current != nullptr; current = current->parent) {
        if (current->session == Mixer::BusSession::Leave) {
            return false;
        }
    }

    return true;
}

void MixerState::connect(Voice& voice, float fadeInSeconds) {
    if (ma_sound_init_from_data_source(&engine, voice.getSource(), MA_SOUND_FLAG_NO_SPATIALIZATION, &voice.bus->group, &voice.handle) != MA_SUCCESS) {
        throw std::runtime_error("A voice could not be created.");
    }

    voice.handleReady = true;
    auto level = std::make_shared<VoiceLevel>(voice.handle, toFrames(fadeInSeconds));
    voice.level = level.get();
    getEffects(voice).addLeading(std::move(level));
}

std::unique_ptr<MixerState::Voice> MixerState::createVoice(const Mixer::PlayOptions& options) {
    Bus& bus = getBus(options.bus);
    auto voice = std::make_unique<Voice>();
    voice->id = nextVoice++;
    voice->bus = &bus;
    voice->home = &bus;
    voice->processMode = options.processMode;
    voice->volume = options.volume;
    voice->priority = options.priority;
    voice->pan = options.pan;
    voice->lowFrequencySend = options.lowFrequencySend;
    voice->panningModel = options.panningModel;
    voice->pitch = options.pitchVariation > 0.0F ? random.range(options.pitch - options.pitchVariation, options.pitch + options.pitchVariation) : options.pitch;
    voice->emitter = options.emitter;
    voice->lastPosition = options.emitter ? options.emitter->position : math::Vec3{};
    voice->setHold(Voice::kSessionHold, yield == Session::Yield::Pause);
    return voice;
}

MixerState::Voice* MixerState::start(std::unique_ptr<Voice> voice, const Mixer::PlayOptions& options) {
    Limited* limited = voice->sound.isValid() ? findLimit(voice->sound) : nullptr;
    if (limited != nullptr && !admits(*limited)) {
        return nullptr;
    }

    connect(*voice, options.fadeIn);
    ma_sound_set_looping(&voice->handle, options.loop ? MA_TRUE : MA_FALSE);
    if (options.startAt > 0.0F) {
        ma_sound_seek_to_second(&voice->handle, options.startAt);
    }

    for (const std::shared_ptr<Effect>& effect : options.effects) {
        getEffects(*voice).add(effect);
    }

    if (limited != nullptr) {
        makeRoomFor(*limited);
        limited->lastPlay = clock;
    }

    makeRoom();
    place(*voice);
    apply(*voice);
    refresh(*voice);

    voices.push_back(std::move(voice));
    return voices.back().get();
}

core::ProcessMode MixerState::resolveMode(const Voice& voice) const noexcept {
    return voice.processMode != core::ProcessMode::Inherit ? voice.processMode : resolveMode(*voice.bus);
}

core::ProcessMode MixerState::resolveMode(const Bus& bus) const noexcept {
    for (const Bus* level = &bus; level != nullptr; level = level->parent) {
        if (level->processMode != core::ProcessMode::Inherit) {
            return level->processMode;
        }
    }

    return core::ProcessMode::Pausable;
}

Mixer::PanningModel MixerState::resolvePanning(const Voice& voice) const noexcept {
    Mixer::PanningModel model = voice.panningModel;
    for (const Bus* level = voice.bus; model == Mixer::PanningModel::Inherit && level != nullptr; level = level->parent) {
        model = level->panningModel;
    }

    if (model == Mixer::PanningModel::Inherit || model == Mixer::PanningModel::Auto) {
        return headphones == Mixer::Headphones::Connected ? Mixer::PanningModel::Hrtf : Mixer::PanningModel::Speakers;
    }

    return model;
}

bool MixerState::isBinaural(const Voice& voice) const noexcept {
    return voice.emitter.has_value() && layout.getChannels() == 2 && resolvePanning(voice) == Mixer::PanningModel::Hrtf;
}

const std::shared_ptr<const HrtfSet>& MixerState::getBinauralSet() {
    if (hrtfSet) {
        return hrtfSet;
    }

    if (!generatedHrtfSet) {
        generatedHrtfSet = std::make_shared<const HrtfSet>(HrtfSet::generate(ma_engine_get_sample_rate(&engine)));
    }

    return generatedHrtfSet;
}

void MixerState::refresh(Voice& voice) {
    if (voice.stopped) {
        return;
    }

    voice.processHeld = !core::FrameClock::canProcess(resolveMode(voice), processPaused);
    const bool play = !voice.isHeld();
    if (play == voice.started) {
        return;
    }

    voice.started = play;
    if (!play) {
        voice.level->stop(toFrames(Mixer::kDeclickSeconds));
        return;
    }

    // Starting a sound at its end would replay it, so a voice that finished while it was held stays finished. A voice that played before comes back with the declick ramp.
    if (ma_sound_at_end(&voice.handle) == MA_TRUE) {
        return;
    }

    if (std::exchange(voice.everStarted, true)) {
        voice.level->resume(toFrames(Mixer::kDeclickSeconds));
    } else {
        ma_sound_start(&voice.handle);
    }

    // The voice waits in the mix for an output that rested, which plays it from its first frame.
    wakeOutput();
}

void MixerState::refreshAll() {
    for (const std::unique_ptr<Voice>& voice : voices) {
        refresh(*voice);
    }
}

// A voice that is not positional keeps the spatial mix that changes nothing. A gain of the highs of 0 takes the deepest cut of the shelf. On a surround layout the pan of a voice turns it from its place toward the front speakers, and the speaker panner places it instead of the balance. A voice that played binaural keeps its binaural panner, which also plays its balance from then on, and starts as one of the binaural voices until the next update ranks them.
void MixerState::apply(Voice& voice) {
    const bool surround = layout.isSurround();
    if (voice.binaural == nullptr && isBinaural(voice)) {
        auto panner = std::make_shared<BinauralPanner>(getBinauralSet());
        voice.binaural = panner.get();
        voice.binauralSlot = true;
        placeBinaural(voice);
        getEffects(voice).addLeading(std::move(panner));
    } else if (voice.binaural != nullptr) {
        placeBinaural(voice);
    }

    const bool balanced = surround || voice.binaural != nullptr;
    voice.level->place(voice.volume * voice.spatial.gain, balanced ? 0.0F : std::clamp(voice.pan + voice.spatial.getBalance(), -1.0F, 1.0F));
    ma_sound_set_pitch(&voice.handle, voice.pitch * voice.spatial.pitch);

    const bool placed = voice.emitter.has_value() || voice.pan != 0.0F;
    if (surround && voice.panner == nullptr && (placed || voice.lowFrequencySend > 0.0F)) {
        ma_uint32 sourceChannels = 0;
        ma_data_source_get_data_format(voice.getSource(), nullptr, &sourceChannels, nullptr, nullptr, 0);
        auto panner = std::make_shared<SpeakerPanner>(layout, sourceChannels);
        voice.panner = panner.get();
        getEffects(voice).addLeading(std::move(panner));
    }

    if (voice.panner != nullptr) {
        const float azimuth = voice.spatial.azimuth + voice.pan * ChannelLayout::kFrontAngle;
        voice.panner->place(placed ? std::optional<float>(azimuth) : std::nullopt, voice.spatial.spread, voice.lowFrequencySend);
    }

    if (voice.highShelf == nullptr && voice.spatial.highGain < 1.0F) {
        auto shelf = std::make_shared<FilterEffect>(FilterEffect::Kind::HighShelf, FilterEffect::Settings{.cutoff = kHighShelfCutoff});
        voice.highShelf = shelf.get();
        getEffects(voice).addLeading(std::move(shelf));
    }

    if (voice.highShelf != nullptr) {
        const float decibels = 20.0F * std::log10(voice.spatial.highGain);
        voice.highShelf->setGain(std::max(decibels, -FilterEffect::kMaxGain));
    }
}

// The direction already turns a binaural voice toward its side, so only the pan of the voice itself lowers the ear away from it. Each ear hears a voice nearby by its own distance from it, with the ears a head radius to each side of the center.
void MixerState::placeBinaural(Voice& voice) const {
    if (!voice.binauralSlot || !isBinaural(voice)) {
        const float pan = std::clamp(voice.pan + voice.spatial.getBalance(), -1.0F, 1.0F);
        voice.binaural->balance(1.0F - std::max(pan, 0.0F), 1.0F + std::min(pan, 0.0F));
        return;
    }

    const Spatializer::Mix& mix = voice.spatial;
    const float distance = std::max(mix.distance, kNearestToHead);
    const float side = distance * std::cos(mix.elevation) * std::sin(mix.azimuth);
    const float radius = HrtfSet::kHeadRadius;
    const float square = distance * distance + radius * radius;
    const float left = distance / std::sqrt(square + 2.0F * radius * side);
    const float right = distance / std::sqrt(square - 2.0F * radius * side);
    const float pan = std::clamp(voice.pan, -1.0F, 1.0F);
    voice.binaural->place(mix.azimuth, mix.elevation, left * (1.0F - std::max(pan, 0.0F)), right * (1.0F + std::min(pan, 0.0F)));
}

void MixerState::place(Voice& voice) const {
    if (!voice.emitter) {
        return;
    }

    const Emitter& emitter = *voice.emitter;
    const math::Vec3 velocity = emitter.velocity.value_or(voice.measuredVelocity);
    voice.spatial = spatializer->spatialize(listener, emitter, velocity, getSpatialization(emitter.space).withFalloff(emitter.falloff));

    // Both ears hear both speakers, while headphones leave the ear away from the voice without any of it, so the mix hands that ear its share unless the platform names speakers.
    if (headphones != Mixer::Headphones::Disconnected) {
        voice.spatial.farEarGain = std::max(voice.spatial.farEarGain, Mixer::kFarEarGain);
    }

    // What blocks the direct sound lowers it and takes its highs away faster, as a wall does.
    const float open = 1.0F - voice.occlusion.direct;
    voice.spatial.gain *= open;
    voice.spatial.highGain *= open * open;
}

void MixerState::setEmitter(Voice& voice, const Emitter& value) {
    if (!voice.emitter || voice.emitter->space != value.space) {
        voice.lastPosition = value.position;
    }

    voice.emitter = value;
    place(voice);
    apply(voice);
}

void MixerState::placeAll() {
    for (const std::unique_ptr<Voice>& voice : voices) {
        place(*voice);
        apply(*voice);
    }
}

void MixerState::shiftOrigin(const math::DVec3& offset) {
    listener.position = offset.rebase(listener.position);

    for (const std::unique_ptr<Voice>& voice : voices) {
        if (!voice->emitter || voice->emitter->space != Emitter::Space::World) {
            continue;
        }

        voice->emitter->position = offset.rebase(voice->emitter->position);
        voice->lastPosition = offset.rebase(voice->lastPosition);
    }

    for (ZoneEntry& entry : zones) {
        if (entry.zone.space == Emitter::Space::World) {
            entry.zone.center = offset.rebase(entry.zone.center);
        }
    }
}

Spatialization& MixerState::getSpatialization(Emitter::Space space) noexcept {
    return spatializations[static_cast<std::size_t>(space)];
}

const Spatialization& MixerState::getSpatialization(Emitter::Space space) const noexcept {
    return spatializations[static_cast<std::size_t>(space)];
}

void MixerState::fill(Voice& voice) const {
    if (!voice.readerSource) {
        return;
    }

    if (ReaderSource::Fill work = voice.readerSource->takeFill()) {
        jobs.schedule(std::move(work), {.pool = core::JobSystem::Pool::Io});
    }
}

void MixerState::retire(Voice& voice) {
    if (!voice.effects) {
        return;
    }

    if (voice.splitter) {
        voice.effects->setDestination(&voice.bus->group);
    }

    voice.effects->removeLeading(*std::exchange(voice.level, nullptr));
    const float tail = voice.effects->getTail();
    if (tail > 0.0F) {
        const auto frames = static_cast<ma_uint64>(std::ceil(tail * static_cast<float>(ma_engine_get_sample_rate(&engine))));
        tails.push_back({std::move(voice.effects), ma_engine_get_time_in_pcm_frames(&engine) + frames});
    }
}

// The splitter is made again only when the number of its outputs changes, and a voice without sends feeds its bus straight from its effects.
void MixerState::route(Voice& voice) {
    std::uint32_t outputs = 1;
    for (const Voice::Send& send : voice.sends) {
        outputs += send.level > 0.0F ? 1U : 0U;
    }

    outputs += voice.zoneSend.bus != nullptr ? 1U : 0U;
    EffectChain& chain = getEffects(voice);
    if (outputs == 1) {
        chain.setDestination(&voice.bus->group);
        voice.splitter.reset();
        return;
    }

    if (!voice.splitter || voice.splitter->getOutputCount() != outputs) {
        auto splitter = std::make_unique<SendSplitter>(*ma_engine_get_node_graph(&engine), ma_engine_get_channels(&engine), outputs);
        chain.setDestination(splitter->get());
        voice.splitter = std::move(splitter);
    }

    voice.splitter->attach(0, &voice.bus->group, 1.0F);
    std::uint32_t slot = 1;
    for (const Voice::Send& send : voice.sends) {
        if (send.level > 0.0F) {
            voice.splitter->attach(slot++, &send.bus->group, 0.0F);
        }
    }

    if (voice.zoneSend.bus != nullptr) {
        voice.splitter->attach(slot, &voice.zoneSend.bus->group, 0.0F);
    }

    applySends(voice);
}

void MixerState::applySends(Voice& voice) const {
    if (!voice.splitter) {
        return;
    }

    const float open = 1.0F - voice.occlusion.reverb;
    std::uint32_t slot = 1;
    for (const Voice::Send& send : voice.sends) {
        if (send.level > 0.0F) {
            voice.splitter->setVolume(slot++, send.level * open);
        }
    }

    if (voice.zoneSend.bus != nullptr) {
        voice.splitter->setVolume(slot, voice.zoneSend.level * open);
    }
}

// The zone of the highest priority that holds a voice decides its bus and its send, and a voice outside every zone plays on its home bus without the send of a zone.
void MixerState::applyZones() {
    for (const std::unique_ptr<Voice>& voice : voices) {
        if (!voice->emitter || voice->stopped) {
            continue;
        }

        const ZoneEntry* inside = nullptr;
        float depth = 0.0F;
        for (const ZoneEntry& entry : zones) {
            const float reached = entry.zone.space == voice->emitter->space ? entry.zone.getDepth(voice->emitter->position) : -1.0F;
            if (reached >= 0.0F && (inside == nullptr || entry.zone.priority >= inside->zone.priority)) {
                inside = &entry;
                depth = reached;
            }
        }

        Bus* bus = voice->home;
        Voice::Send zoneSend{};
        if (inside != nullptr) {
            const Mixer::Zone& zone = inside->zone;
            bus = zone.bus ? &getBus(*zone.bus) : voice->home;
            const float weight = zone.blend > 0.0F ? std::min(depth / zone.blend, 1.0F) : 1.0F;
            zoneSend = zone.reverbBus ? Voice::Send{&getBus(*zone.reverbBus), zone.send * weight} : Voice::Send{};
        }

        if (bus != voice->bus || zoneSend.bus != voice->zoneSend.bus) {
            voice->bus = bus;
            voice->zoneSend = zoneSend;
            route(*voice);
            refresh(*voice);
        } else if (zoneSend.level != voice->zoneSend.level) {
            voice->zoneSend = zoneSend;
            applySends(*voice);
        }
    }
}

EffectChain& MixerState::getEffects(Voice& voice) {
    if (!voice.effects) {
        voice.effects = std::make_unique<EffectChain>(engine, &voice.handle, &voice.bus->group);
    }

    return *voice.effects;
}

void MixerState::advance(float deltaSeconds) {
    if (!output.isSilent()) {
        silentFrames = 0.0;
        return;
    }

    // The fraction of a frame left over carries into the next update, so the mix keeps exact time over many frames.
    silentFrames += static_cast<double>(std::max(deltaSeconds, 0.0F)) * static_cast<double>(ma_engine_get_sample_rate(&engine));
    auto frames = static_cast<ma_uint64>(silentFrames);
    silentFrames -= static_cast<double>(frames);
    if (isPlaying() || !tails.empty() || taps.size() > 0) {
        stayAwake(0.0F);
    }

    if (clock >= restsAt) {
        ma_engine_set_time_in_pcm_frames(&engine, ma_engine_get_time_in_pcm_frames(&engine) + frames);
        return;
    }

    silentBlock.resize(kSilentBlockFrames * ma_engine_get_channels(&engine));
    while (frames > 0) {
        const ma_uint64 block = std::min(frames, kSilentBlockFrames);
        ma_engine_read_pcm_frames(&engine, silentBlock.data(), block, nullptr);
        taps.deliver(Mixer::kMaster, silentBlock.data(), block);
        frames -= block;
    }
}

bool MixerState::isPlaying() const noexcept {
    return std::ranges::any_of(voices, [](const std::unique_ptr<Voice>& voice) { return ma_sound_is_playing(&voice->handle) == MA_TRUE; });
}

void MixerState::followRest() {
    if (isPlaying() || !tails.empty() || taps.size() > 0) {
        wakeOutput();
    } else if (clock >= outputRestsAt && output.getQuietSeconds() >= kRestSeconds) {
        output.rest();
    }
}

void MixerState::wakeOutput() {
    outputRestsAt = clock + static_cast<double>(kRestSeconds);
    output.wake();
}

void MixerState::stayAwake(float seconds) noexcept {
    restsAt = std::max(restsAt, clock + static_cast<double>(seconds + kSettleSeconds));
}

void MixerState::releaseFinished() {
    for (auto voice = voices.begin(); voice != voices.end();) {
        const bool finished = ((*voice)->stopped || !(*voice)->isHeld()) && ma_sound_is_playing(&(*voice)->handle) == MA_FALSE;
        if (!finished) {
            ++voice;
            continue;
        }

        if ((*voice)->buffering) {
            bufferingChanges.push_back({.voice = (*voice)->id, .buffering = false});
        }

        const std::string* failure = (*voice)->readerSource ? (*voice)->readerSource->findFailure() : nullptr;
        if (failure != nullptr && !(*voice)->stopped) {
            playbackFailures.push_back({.voice = (*voice)->id, .message = *failure});
        }

        retire(**voice);
        voice = voices.erase(voice);
    }

    const ma_uint64 now = ma_engine_get_time_in_pcm_frames(&engine);
    std::erase_if(tails, [now](const Tail& tail) { return tail.endFrame <= now; });
}

void MixerState::followBuffering() {
    for (const std::unique_ptr<Voice>& voice : voices) {
        const bool buffering = voice->readerSource && voice->readerSource->isBuffering();
        if (buffering == voice->buffering) {
            continue;
        }

        voice->buffering = buffering;
        bufferingChanges.push_back({.voice = voice->id, .buffering = buffering});
    }
}

void MixerState::spatialize(float deltaSeconds) {
    // Velocities come from the movement since the last update, and an update without elapsed time sees every voice at rest.
    const float rate = deltaSeconds > 0.0F ? 1.0F / deltaSeconds : 0.0F;

    applyZones();

    binauralCandidates.clear();
    for (const std::unique_ptr<Voice>& voice : voices) {
        if (!voice->emitter) {
            continue;
        }

        voice->measuredVelocity = (voice->emitter->position - voice->lastPosition) * rate;
        voice->lastPosition = voice->emitter->position;
        place(*voice);
        if (isBinaural(*voice)) {
            binauralCandidates.push_back(voice.get());
        }
    }

    // The loudest voices play binaural, by their volume and the gain of their place.
    const auto binauralCount = static_cast<std::ptrdiff_t>(std::min(binauralCandidates.size(), maxBinauralVoices));
    std::ranges::nth_element(binauralCandidates, binauralCandidates.begin() + binauralCount, std::greater<>{}, [](const Voice* voice) { return voice->volume * voice->spatial.gain; });
    for (std::size_t index = 0; index < binauralCandidates.size(); ++index) {
        binauralCandidates[index]->binauralSlot = std::cmp_less(index, binauralCount);
    }

    for (const std::unique_ptr<Voice>& voice : voices) {
        if (voice->emitter) {
            apply(*voice);
        }
    }
}

// A voice that something holds already went quiet with its own ramp, so its stop changes nothing more. Another stop ends a voice that fades out only sooner, never later.
void MixerState::fadeOut(Voice& voice, float seconds) {
    const bool fading = std::exchange(voice.stopped, true);
    if (!voice.started) {
        return;
    }

    const std::uint32_t frames = toFrames(std::max(seconds, Mixer::kDeclickSeconds));
    const ma_uint64 silentAt = ma_engine_get_time_in_pcm_frames(&engine) + frames;
    if (fading && silentAt >= voice.silentAt) {
        return;
    }

    voice.silentAt = silentAt;
    voice.level->stop(frames);
}

MixerState::Limited* MixerState::findLimit(const Sound& sound) {
    const auto found = limits.find(sound.getData().get());
    if (found == limits.end()) {
        return nullptr;
    }

    // A limit whose sound went away belongs to no sound, even when new data takes the same address.
    if (found->second.sound.expired()) {
        limits.erase(found);
        return nullptr;
    }

    return &found->second;
}

bool MixerState::admits(const Limited& limited) const {
    if (limited.lastPlay && clock - *limited.lastPlay < static_cast<double>(limited.limit.cooldown)) {
        return false;
    }

    if (limited.limit.voices == 0 || limited.limit.steal != Mixer::Limit::Steal::None) {
        return true;
    }

    const SoundData* data = limited.sound.lock().get();
    const auto playing = std::ranges::count_if(voices, [data](const std::unique_ptr<Voice>& voice) { return !voice->stopped && voice->sound.getData().get() == data; });
    return static_cast<std::size_t>(playing) < limited.limit.voices;
}

void MixerState::makeRoomFor(Limited& limited) {
    if (limited.limit.voices == 0) {
        return;
    }

    const SoundData* data = limited.sound.lock().get();
    for (;;) {
        Voice* victim = nullptr;
        std::size_t playing = 0;
        for (const std::unique_ptr<Voice>& voice : voices) {
            if (voice->stopped || voice->sound.getData().get() != data) {
                continue;
            }

            ++playing;
            const bool quieter = victim != nullptr && limited.limit.steal == Mixer::Limit::Steal::Quietest && voice->volume < victim->volume;
            if (victim == nullptr || quieter) {
                victim = voice.get();
            }
        }

        if (playing < limited.limit.voices) {
            return;
        }

        fadeOut(*victim, 0.0F);
    }
}

void MixerState::makeRoom() {
    for (;;) {
        Voice* victim = nullptr;
        std::size_t playing = 0;
        for (const std::unique_ptr<Voice>& voice : voices) {
            if (voice->stopped) {
                continue;
            }

            ++playing;

            if (victim == nullptr || (victim->music && !voice->music)) {
                victim = voice.get();
                continue;
            }

            const bool lower = voice->priority < victim->priority || (voice->priority == victim->priority && voice->volume < victim->volume);
            if (voice->music == victim->music && lower) {
                victim = voice.get();
            }
        }

        if (playing < maxVoices) {
            return;
        }

        fadeOut(*victim, 0.0F);
    }
}

} // namespace haylen::audio
