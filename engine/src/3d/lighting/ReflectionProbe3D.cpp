#include "haylen/3d/lighting/ReflectionProbe3D.hpp"

#include <bit>
#include <cmath>
#include <format>
#include <stdexcept>

namespace haylen::lighting3d {

ReflectionProbe3D ReflectionProbe3D::check(const ReflectionProbe3D& value) {
    if (!value.position.isFinite() || !value.captureOffset.isFinite()) {
        throw std::invalid_argument("The position and the capture offset of a reflection probe must hold finite numbers.");
    }

    const math::Quat& rotation = value.rotation;
    const float length = std::sqrt(rotation.x * rotation.x + rotation.y * rotation.y + rotation.z * rotation.z + rotation.w * rotation.w);
    if (!(std::isfinite(length) && length > 0.0F)) {
        throw std::invalid_argument("The rotation of a reflection probe must be a finite quaternion longer than 0.");
    }

    if (!value.size.isFinite() || !(value.size.x > 0.0F && value.size.y > 0.0F && value.size.z > 0.0F)) {
        throw std::invalid_argument("The size of a reflection probe must be a finite width, height and depth in meters above 0.");
    }

    if (!(std::isfinite(value.blendDistance) && value.blendDistance >= 0.0F)) {
        throw std::invalid_argument("The blend distance of a reflection probe must be a finite number of meters of 0 or more.");
    }

    if (!(std::isfinite(value.intensity) && value.intensity >= 0.0F)) {
        throw std::invalid_argument("The intensity of a reflection probe must be a finite number of 0 or more.");
    }

    if (value.resolution < kMinResolution || value.resolution > kMaxResolution || !std::has_single_bit(static_cast<unsigned>(value.resolution))) {
        throw std::invalid_argument(std::format("The resolution of a reflection probe must be a power of 2 from {} to {}.", kMinResolution, kMaxResolution));
    }

    if (!(std::isfinite(value.updateInterval) && value.updateInterval >= 0.0F)) {
        throw std::invalid_argument("The update interval of a reflection probe must be a finite number of seconds of 0 or more.");
    }

    if (value.facesPerFrame && (*value.facesPerFrame < 1 || *value.facesPerFrame > kMaxFacesPerFrame)) {
        throw std::invalid_argument(std::format("A reflection probe draws from 1 to {} faces of its capture in a frame.", kMaxFacesPerFrame));
    }

    if (!(value.nearPlane > 0.0F && value.farPlane > value.nearPlane && std::isfinite(value.farPlane))) {
        throw std::invalid_argument("The near plane of a reflection probe must be above 0 meters and its far plane a finite distance beyond it.");
    }

    const math::Color& color = value.clearColor;
    if (!(std::isfinite(color.r) && std::isfinite(color.g) && std::isfinite(color.b) && std::isfinite(color.a))) {
        throw std::invalid_argument("The clear color of a reflection probe must hold finite numbers.");
    }

    ReflectionProbe3D checked = value;
    checked.rotation = {rotation.x / length, rotation.y / length, rotation.z / length, rotation.w / length};
    return checked;
}

} // namespace haylen::lighting3d
