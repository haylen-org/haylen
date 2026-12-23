#include "haylen/3d/lighting/FogVolume3D.hpp"

#include <array>
#include <cmath>
#include <format>
#include <stdexcept>
#include <string_view>

#include "haylen/3d/lighting/Fog3D.hpp"

namespace haylen::lighting3d {

FogVolume3D FogVolume3D::check(const FogVolume3D& value) {
    struct Bound {
        std::string_view name;
        float value = 0.0F;
        float least = 0.0F;
        float most = 0.0F;
    };

    const std::array<Bound, 5> bounds{{
        {.name = "density", .value = value.density, .most = Fog3D::kMaxDensity},
        {.name = "share of the environment", .value = value.environment, .most = 1.0F},
        {.name = "scattering", .value = value.scattering, .most = 1.0F},
        {.name = "anisotropy", .value = value.anisotropy, .least = -Fog3D::kMaxAnisotropy, .most = Fog3D::kMaxAnisotropy},
        {.name = "noise", .value = value.noise, .most = 1.0F},
    }};
    for (const Bound& bound : bounds) {
        if (!(bound.value >= bound.least && bound.value <= bound.most)) {
            throw std::invalid_argument(std::format("The {} of a volume of fog must be a number from {} to {}.", bound.name, bound.least, bound.most));
        }
    }

    if (!value.position.isFinite()) {
        throw std::invalid_argument("The position of a volume of fog must hold finite numbers.");
    }

    const math::Quat& rotation = value.rotation;
    const float length = std::sqrt(rotation.x * rotation.x + rotation.y * rotation.y + rotation.z * rotation.z + rotation.w * rotation.w);
    if (!(std::isfinite(length) && length > 0.0F)) {
        throw std::invalid_argument("The rotation of a volume of fog must be a finite quaternion longer than 0.");
    }

    if (!value.size.isFinite() || !(value.size.x > 0.0F && value.size.y > 0.0F && value.size.z > 0.0F)) {
        throw std::invalid_argument("The size of a volume of fog must be a finite width, height and depth in meters above 0.");
    }

    if (!std::isfinite(value.fadeDistance) || value.fadeDistance < 0.0F) {
        throw std::invalid_argument("The fade distance of a volume of fog must be a finite number of meters of 0 or more.");
    }

    const math::Color& color = value.color;
    if (!std::isfinite(color.r) || !std::isfinite(color.g) || !std::isfinite(color.b) || !std::isfinite(value.intensity) || value.intensity < 0.0F) {
        throw std::invalid_argument("The color of a volume of fog must hold finite numbers, and its intensity must be a finite number of 0 or more.");
    }

    const math::Color& tint = value.tint;
    if (!std::isfinite(tint.r) || !std::isfinite(tint.g) || !std::isfinite(tint.b)) {
        throw std::invalid_argument("The tint of a volume of fog must hold finite numbers.");
    }

    if (!std::isfinite(value.noiseSize) || value.noiseSize <= 0.0F || !value.noiseVelocity.isFinite()) {
        throw std::invalid_argument("The noise size of a volume of fog must be a finite number of meters above 0, and its noise velocity must hold finite numbers.");
    }

    FogVolume3D checked = value;
    checked.rotation = {rotation.x / length, rotation.y / length, rotation.z / length, rotation.w / length};
    return checked;
}

} // namespace haylen::lighting3d
