#include "haylen/audio/Spatialization.hpp"

#include <algorithm>
#include <cmath>

#include "haylen/math/Math.hpp"

namespace haylen::audio {

Spatialization Spatialization::getDefault(Emitter::Space space) noexcept {
    if (space == Emitter::Space::Plane) {
        return {};
    }

    return {.model = Model::Inverse, .minDistance = 1.0F, .maxDistance = 500.0F, .rolloff = 1.0F, .panDistance = 1.0F, .doppler = 1.0F, .speedOfSound = 343.0F, .airAbsorption = 0.05F};
}

Spatialization Spatialization::withFalloff(const std::optional<Emitter::Falloff>& falloff) const noexcept {
    Spatialization settings = *this;
    if (falloff) {
        settings.model = falloff->model;
        settings.minDistance = falloff->minDistance;
        settings.maxDistance = falloff->maxDistance;
        settings.rolloff = falloff->rolloff;
    }

    return settings;
}

float Spatialization::getGain(float distance) const noexcept {
    const float clamped = std::clamp(distance, minDistance, maxDistance);
    switch (model) {
    case Model::Linear:
        return math::Math::saturate(1.0F - rolloff * (clamped - minDistance) / (maxDistance - minDistance));
    case Model::Inverse:
        return minDistance / (minDistance + rolloff * (clamped - minDistance));
    case Model::Exponential:
        return std::pow(clamped / minDistance, -rolloff);
    }

    return 1.0F;
}

float Spatialization::getHighGain(float distance) const noexcept {
    const float absorbed = airAbsorption * (std::clamp(distance, minDistance, maxDistance) - minDistance);
    return std::pow(10.0F, -absorbed / 20.0F);
}

float Spatialization::getDopplerPitch(math::Vec3 offset, math::Vec3 listenerVelocity, math::Vec3 voiceVelocity) const noexcept {
    const float distance = offset.getLength();
    if (doppler <= 0.0F || distance <= 0.0F) {
        return 1.0F;
    }

    // Speeds along the line from the listener to the voice, positive when the two approach each other.
    const math::Vec3 direction = offset / distance;
    const float listenerApproach = math::Vec3::dot(listenerVelocity, direction) * doppler;
    const float voiceApproach = -math::Vec3::dot(voiceVelocity, direction) * doppler;
    const float remaining = speedOfSound - voiceApproach;
    const float ratio = remaining > 0.0F ? (speedOfSound + listenerApproach) / remaining : kMaxDopplerPitch;
    return std::clamp(ratio, kMinDopplerPitch, kMaxDopplerPitch);
}

} // namespace haylen::audio
