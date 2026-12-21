#include "haylen/audio/PanSpatializer.hpp"

#include <algorithm>
#include <cmath>

#include "haylen/audio/ChannelLayout.hpp"

namespace haylen::audio {

Spatializer::Mix PanSpatializer::spatialize(const Listener& listener, const Emitter& emitter, math::Vec3 velocity, const Spatialization& settings) {
    const math::Vec3 offset = emitter.position - listener.position;
    const math::Vec3 right = math::Vec3::cross(listener.forward, listener.up).getNormalized();
    const float distance = offset.getLength();
    const float angle = getConeAngle(emitter, offset);
    const float gain = settings.getGain(distance) * emitter.cone.getGain(angle);
    const float highGain = settings.getHighGain(distance) * emitter.cone.getHighGain(angle);
    Mix mix{.gain = gain, .pan = getPan(emitter, offset, right, settings), .pitch = settings.getDopplerPitch(offset, listener.velocity, velocity), .highGain = highGain};
    place(mix, listener, emitter, offset, right, settings);
    return mix;
}

// The spread grows as the emitter comes within the pan distance and as its direction leaves the plane of the speakers, so a voice at the head of the listener or right above it plays from every speaker. The plane sounds from the front between the speakers of a stereo pair, level with the ears, and measures its distance in meters through its speed of sound.
void PanSpatializer::place(Mix& mix, const Listener& listener, const Emitter& emitter, math::Vec3 offset, math::Vec3 right, const Spatialization& settings) {
    const float distance = offset.getLength();
    if (emitter.space == Emitter::Space::Plane) {
        mix.azimuth = mix.pan * ChannelLayout::kFrontAngle;
        mix.distance = distance * kSpeedOfSound / settings.speedOfSound;
        return;
    }

    const math::Vec3 up = math::Vec3::cross(right, listener.forward).getNormalized();
    const float side = math::Vec3::dot(offset, right);
    const float ahead = math::Vec3::dot(offset, listener.forward.getNormalized());
    const float level = std::hypot(side, ahead);
    mix.azimuth = level > 0.0F ? std::atan2(side, ahead) : 0.0F;
    mix.elevation = distance > 0.0F ? std::atan2(math::Vec3::dot(offset, up), level) : 0.0F;
    mix.distance = distance;
    const float focus = distance > 0.0F ? std::min(distance / settings.panDistance, level / distance) : 0.0F;
    mix.spread = 1.0F - std::clamp(focus, 0.0F, 1.0F);
}

float PanSpatializer::getPan(const Emitter& emitter, math::Vec3 offset, math::Vec3 right, const Spatialization& settings) noexcept {
    const float side = math::Vec3::dot(offset, right);
    const float span = emitter.space == Emitter::Space::Plane ? settings.panDistance : std::max(offset.getLength(), settings.panDistance);
    return std::clamp(side / span, -1.0F, 1.0F);
}

// The angle runs between the direction of the emitter and the line from the emitter to the listener, and a listener at the emitter hears it from the front.
float PanSpatializer::getConeAngle(const Emitter& emitter, math::Vec3 offset) {
    const float distance = offset.getLength();
    if (distance <= 0.0F) {
        return 0.0F;
    }

    const math::Vec3 toListener = -offset / distance;
    const float cosine = math::Vec3::dot(emitter.direction.getNormalized(), toListener);
    return std::acos(std::clamp(cosine, -1.0F, 1.0F));
}

} // namespace haylen::audio
