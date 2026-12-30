#include "haylen/audio/MixerValues.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <limits>

#include "haylen/core/ContractError.hpp"

namespace haylen::audio {

Emitter MixerValues::toEmitter(const SpatializerClient::Emitter& value) noexcept {
    Emitter emitter{.space = value.space, .position = value.position, .velocity = {}, .direction = value.direction, .cone = toCone(value.cone)};
    if (!value.measuresVelocity) {
        emitter.velocity = value.velocity;
    }

    if (value.ownFalloff) {
        emitter.falloff = Emitter::Falloff{.model = value.falloff.model, .minDistance = value.falloff.minDistance, .maxDistance = value.falloff.maxDistance, .rolloff = value.falloff.rolloff};
    }

    return emitter;
}

SpatializerClient::Emitter MixerValues::fromEmitter(const Emitter& value) noexcept {
    const Emitter::Falloff falloff = value.falloff.value_or(Emitter::Falloff{});
    return {.space = value.space, .position = value.position, .measuresVelocity = !value.velocity.has_value(), .velocity = value.velocity.value_or(math::Vec3{}), .direction = value.direction, .cone = fromCone(value.cone), .ownFalloff = value.falloff.has_value(), .falloff = {.model = falloff.model, .minDistance = falloff.minDistance, .maxDistance = falloff.maxDistance, .rolloff = falloff.rolloff, .next = nullptr}, .next = nullptr};
}

Listener MixerValues::toListener(const SpatializerClient::Listener& value) noexcept {
    return {.position = value.position, .forward = value.forward, .up = value.up, .velocity = value.velocity};
}

SpatializerClient::Listener MixerValues::fromListener(const Listener& value) noexcept {
    return {.position = value.position, .forward = value.forward, .up = value.up, .velocity = value.velocity, .next = nullptr};
}

Spatialization MixerValues::toSpatialization(const SpatializerClient::Spatialization& value) noexcept {
    return {.model = value.model, .minDistance = value.minDistance, .maxDistance = value.maxDistance, .rolloff = value.rolloff, .panDistance = value.panDistance, .doppler = value.doppler, .speedOfSound = value.speedOfSound, .airAbsorption = value.airAbsorption};
}

SpatializerClient::Spatialization MixerValues::fromSpatialization(const Spatialization& value) noexcept {
    return {.model = value.model, .minDistance = value.minDistance, .maxDistance = value.maxDistance, .rolloff = value.rolloff, .panDistance = value.panDistance, .doppler = value.doppler, .speedOfSound = value.speedOfSound, .airAbsorption = value.airAbsorption, .next = nullptr};
}

Spatializer::Mix MixerValues::toMix(const SpatializerClient::SpatialMix& value) noexcept {
    return {.gain = value.gain, .pan = value.pan, .pitch = value.pitch, .highGain = value.highGain, .azimuth = value.azimuth, .spread = value.spread, .elevation = value.elevation, .distance = value.distance, .farEarGain = value.farEarGain};
}

SpatializerClient::SpatialMix MixerValues::fromMix(const Spatializer::Mix& value) noexcept {
    return {.gain = value.gain, .pan = value.pan, .pitch = value.pitch, .highGain = value.highGain, .azimuth = value.azimuth, .spread = value.spread, .elevation = value.elevation, .distance = value.distance, .farEarGain = value.farEarGain, .next = nullptr};
}

Mixer::Limit MixerValues::toLimit(const MixerClient::Limit& value) noexcept {
    return {.voices = value.voices, .cooldown = value.cooldown, .steal = value.steal};
}

MixerClient::Limit MixerValues::fromLimit(const Mixer::Limit& value) noexcept {
    const std::size_t voices = std::min<std::size_t>(value.voices, std::numeric_limits<std::uint32_t>::max());
    return {.voices = static_cast<std::uint32_t>(voices), .cooldown = value.cooldown, .steal = value.steal, .next = nullptr};
}

// A bus of 0 leaves the zone without that bus.
Mixer::Zone MixerValues::toZone(const MixerClient::Zone& value) {
    Mixer::Zone zone{.space = value.space, .shape = value.shape, .center = value.center, .halfExtents = value.halfExtents, .radius = value.radius, .rotation = value.rotation, .blend = value.blend, .send = value.send, .priority = value.priority};
    if (value.bus != 0) {
        zone.bus = toBus(value.bus);
    }

    if (value.reverbBus != 0) {
        zone.reverbBus = toBus(value.reverbBus);
    }

    return zone;
}

MixerClient::Zone MixerValues::fromZone(const Mixer::Zone& value) noexcept {
    return {.space = value.space, .shape = value.shape, .center = value.center, .halfExtents = value.halfExtents, .radius = value.radius, .rotation = value.rotation, .blend = value.blend, .bus = value.bus ? fromBus(*value.bus) : 0, .reverbBus = value.reverbBus ? fromBus(*value.reverbBus) : 0, .send = value.send, .priority = value.priority, .next = nullptr};
}

MixerClient::PlayOptions MixerValues::makePlayOptions(HaylenHandle bus) noexcept {
    const Mixer::PlayOptions defaults;
    return {.bus = bus, .volume = defaults.volume, .pitch = defaults.pitch, .pitchVariation = defaults.pitchVariation, .pan = defaults.pan, .lowFrequencySend = defaults.lowFrequencySend, .loop = defaults.loop, .fadeIn = defaults.fadeIn, .startAt = defaults.startAt, .positional = false, .emitter = {}, .processMode = defaults.processMode, .effects = {}, .priority = defaults.priority, .loopStart = defaults.loopStart, .loopEnd = 0.0F, .panningModel = defaults.panningModel, .next = nullptr};
}

MixerClient::MusicOptions MixerValues::makeMusicOptions(HaylenHandle bus) noexcept {
    const Mixer::MusicOptions defaults;
    return {.bus = bus, .volume = defaults.volume, .fade = defaults.fade, .loop = defaults.loop, .startAt = defaults.startAt, .loopStart = defaults.loopStart, .loopEnd = 0.0F, .next = nullptr};
}

// A mixer answers `notFound` for a name without a bus, and every other failure goes on to the caller.
std::optional<HaylenHandle> MixerValues::findBus(const MixerClient& mixer, std::string_view name) {
    try {
        return mixer.findBus(name);
    } catch (const core::ContractError& error) {
        if (error.getResult() != HAYLEN_RESULT_NOT_FOUND) {
            throw;
        }

        return std::nullopt;
    }
}

Mixer::BusId MixerValues::toBus(HaylenHandle bus) {
    if (bus == 0 || bus > std::numeric_limits<std::uint32_t>::max()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The bus {} was removed or never added. Ask for it again with \"findBus\".", bus));
    }

    return Mixer::BusId{static_cast<std::uint32_t>(bus - 1)};
}

HaylenHandle MixerValues::fromBus(Mixer::BusId bus) noexcept {
    return HaylenHandle{bus.value} + 1;
}

Emitter::Cone MixerValues::toCone(const SpatializerClient::Cone& value) noexcept {
    return {.innerAngle = value.innerAngle, .outerAngle = value.outerAngle, .outerGain = value.outerGain, .outerHighGain = value.outerHighGain};
}

SpatializerClient::Cone MixerValues::fromCone(const Emitter::Cone& value) noexcept {
    return {.innerAngle = value.innerAngle, .outerAngle = value.outerAngle, .outerGain = value.outerGain, .outerHighGain = value.outerHighGain, .next = nullptr};
}

} // namespace haylen::audio
