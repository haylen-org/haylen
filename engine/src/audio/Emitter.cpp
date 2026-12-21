#include "haylen/audio/Emitter.hpp"

namespace haylen::audio {

float Emitter::Cone::getGain(float angle) const noexcept {
    return math::Math::lerp(1.0F, outerGain, getOuterShare(angle));
}

float Emitter::Cone::getHighGain(float angle) const noexcept {
    return math::Math::lerp(1.0F, outerHighGain, getOuterShare(angle));
}

float Emitter::Cone::getOuterShare(float angle) const noexcept {
    const float inner = innerAngle * 0.5F;
    const float outer = outerAngle * 0.5F;
    if (angle <= inner) {
        return 0.0F;
    }

    if (angle >= outer) {
        return 1.0F;
    }

    return (angle - inner) / (outer - inner);
}

Emitter Emitter::onPlane(math::Vec2 position) noexcept {
    return {.space = Space::Plane, .position = {position.x, position.y, 0.0F}};
}

} // namespace haylen::audio
