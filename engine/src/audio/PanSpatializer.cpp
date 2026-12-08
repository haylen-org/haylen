#include "haylen/audio/PanSpatializer.hpp"

#include <algorithm>
#include <cmath>

namespace haylen::audio {

Spatializer::Mix PanSpatializer::spatialize(const Listener& listener, const Emitter& emitter, math::Vec3 velocity, const Spatialization& settings) {
    const math::Vec3 offset = emitter.position - listener.position;
    const math::Vec3 right = math::Vec3::cross(listener.forward, listener.up).getNormalized();
    const float gain = settings.getGain(offset.getLength()) * getConeGain(emitter, offset);
    return {.gain = gain, .pan = getPan(emitter, offset, right, settings), .pitch = settings.getDopplerPitch(offset, listener.velocity, velocity)};
}

float PanSpatializer::getPan(const Emitter& emitter, math::Vec3 offset, math::Vec3 right, const Spatialization& settings) noexcept {
    const float side = math::Vec3::dot(offset, right);
    const float span = emitter.space == Emitter::Space::Plane ? settings.panDistance : std::max(offset.getLength(), settings.panDistance);
    return std::clamp(side / span, -1.0F, 1.0F);
}

// The angle runs between the direction of the emitter and the line from the emitter to the listener, and a listener at the emitter hears it from the front.
float PanSpatializer::getConeGain(const Emitter& emitter, math::Vec3 offset) {
    const float distance = offset.getLength();
    if (distance <= 0.0F) {
        return 1.0F;
    }

    const math::Vec3 toListener = -offset / distance;
    const float cosine = math::Vec3::dot(emitter.direction.getNormalized(), toListener);
    return emitter.cone.getGain(std::acos(std::clamp(cosine, -1.0F, 1.0F)));
}

} // namespace haylen::audio
