#include "haylen/3d/lighting/LightProbeGrid3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <format>
#include <stdexcept>

namespace haylen::lighting3d {

LightProbeGrid3D LightProbeGrid3D::check(const LightProbeGrid3D& value) {
    // clang-format off
    const auto isAmount = [](float amount) {
        return std::isfinite(amount) && amount >= 0.0F;
    };
    // clang-format on
    if (!value.position.isFinite()) {
        throw std::invalid_argument("The position of a grid of light probes must hold finite numbers.");
    }

    const math::Quat& rotation = value.rotation;
    const float length = std::sqrt(rotation.x * rotation.x + rotation.y * rotation.y + rotation.z * rotation.z + rotation.w * rotation.w);
    if (!(std::isfinite(length) && length > 0.0F)) {
        throw std::invalid_argument("The rotation of a grid of light probes must be a finite quaternion longer than 0.");
    }

    if (!value.size.isFinite() || !(value.size.x > 0.0F && value.size.y > 0.0F && value.size.z > 0.0F)) {
        throw std::invalid_argument("The size of a grid of light probes must be a finite width, height and depth in meters above 0.");
    }

    LightProbes3D::checkCounts(value.counts);
    if (value.levels < 1 || value.levels > kMaxLevels) {
        throw std::invalid_argument(std::format("A grid of light probes has from 1 to {} levels.", kMaxLevels));
    }

    if (!isAmount(value.blendDistance) || !isAmount(value.normalBias)) {
        throw std::invalid_argument("The blend distance and the normal bias of a grid of light probes must be finite numbers of meters of 0 or more.");
    }

    if (!isAmount(value.intensity)) {
        throw std::invalid_argument("The intensity of a grid of light probes must be a finite number of 0 or more.");
    }

    if (value.resolution < kMinResolution || value.resolution > kMaxResolution || !std::has_single_bit(static_cast<unsigned>(value.resolution))) {
        throw std::invalid_argument(std::format("The resolution of a grid of light probes must be a power of 2 from {} to {}.", kMinResolution, kMaxResolution));
    }

    if (!isAmount(value.updateInterval)) {
        throw std::invalid_argument("The update interval of a grid of light probes must be a finite number of seconds of 0 or more.");
    }

    if (value.probesPerFrame < 1 || value.probesPerFrame > kMaxProbesPerFrame) {
        throw std::invalid_argument(std::format("A grid of light probes captures from 1 to {} probes in a frame.", kMaxProbesPerFrame));
    }

    if (value.bounces < 1 || value.bounces > kMaxBounces) {
        throw std::invalid_argument(std::format("The light of a grid of light probes takes from 1 to {} bounces.", kMaxBounces));
    }

    if (value.raysPerProbe < kMinRaysPerProbe || value.raysPerProbe > kMaxRaysPerProbe) {
        throw std::invalid_argument(std::format("Each probe of a grid of light probes sends from {} to {} rays.", kMinRaysPerProbe, kMaxRaysPerProbe));
    }

    if (!(value.hysteresis >= 0.0F && value.hysteresis <= kMaxHysteresis)) {
        throw std::invalid_argument(std::format("The hysteresis of a grid of light probes must be a number from 0 to {}.", kMaxHysteresis));
    }

    if (!(value.nearPlane > 0.0F && value.farPlane > value.nearPlane && std::isfinite(value.farPlane))) {
        throw std::invalid_argument("The near plane of a grid of light probes must be above 0 meters and its far plane a finite distance beyond it.");
    }

    const math::Color& color = value.clearColor;
    if (!(std::isfinite(color.r) && std::isfinite(color.g) && std::isfinite(color.b) && std::isfinite(color.a))) {
        throw std::invalid_argument("The clear color of a grid of light probes must hold finite numbers.");
    }

    LightProbeGrid3D checked = value;
    checked.rotation = {rotation.x / length, rotation.y / length, rotation.z / length, rotation.w / length};
    return checked;
}

math::Vec3 LightProbeGrid3D::getProbeOffset(const std::array<int, 3>& counts, math::Vec3 size, std::size_t index) noexcept {
    const auto [across, up, back] = counts;
    const int place = static_cast<int>(index);
    const math::Vec3 share{static_cast<float>(place % across) / static_cast<float>(across - 1), static_cast<float>(place / (across * back)) / static_cast<float>(up - 1), static_cast<float>(place / across % back) / static_cast<float>(back - 1)};
    return (share - math::Vec3{0.5F, 0.5F, 0.5F}) * size;
}

math::Vec3 LightProbeGrid3D::getProbePosition(std::size_t index) const noexcept {
    return position + rotation.rotate(getProbeOffset(getCounts(), size, index));
}

math::Vec3 LightProbeGrid3D::getLevelSize(int level) const noexcept {
    return size * static_cast<float>(1 << level);
}

math::Vec3 LightProbeGrid3D::getLevelCell(int level) const noexcept {
    const std::array<int, 3>& held = getCounts();
    return getLevelSize(level) / math::Vec3{static_cast<float>(held[0] - 1), static_cast<float>(held[1] - 1), static_cast<float>(held[2] - 1)};
}

// Each level takes its share of what the smaller ones left. A level of several also fades over its last cells, inside its box.
float LightProbeGrid3D::getShare(math::Vec3 point) const noexcept {
    const math::Vec3 place = math::Quat{-rotation.x, -rotation.y, -rotation.z, rotation.w}.rotate(point - position);
    const math::Vec3 across{std::abs(place.x), std::abs(place.y), std::abs(place.z)};
    const int held = getLevelCount();
    float left = 1.0F;
    for (int level = 0; level < held; ++level) {
        const math::Vec3 inner = getLevelSize(level) * 0.5F - across;
        const float outside = math::Vec3{std::max(-inner.x, 0.0F), std::max(-inner.y, 0.0F), std::max(-inner.z, 0.0F)}.getLength();
        float share = outside <= 0.0F ? 1.0F : 0.0F;
        if (held > 1) {
            const math::Vec3 cells = inner / getLevelCell(level);
            share = std::clamp(std::min({cells.x, cells.y, cells.z}), 0.0F, 1.0F);
        } else if (outside > 0.0F && blendDistance > 0.0F) {
            share = std::max(1.0F - outside / blendDistance, 0.0F);
        }

        left *= 1.0F - share;
    }

    return 1.0F - left;
}

std::optional<LightHarmonics3D> LightProbeGrid3D::sample(math::Vec3 point) const {
    if (!probes) {
        return std::nullopt;
    }

    const math::Vec3 place = math::Quat{-rotation.x, -rotation.y, -rotation.z, rotation.w}.rotate(point - position) / size + math::Vec3{0.5F, 0.5F, 0.5F};
    if (!probes->isLit(place)) {
        return std::nullopt;
    }

    LightHarmonics3D light;
    light.add(probes->sample(place).getRotated(rotation), intensity);
    return light;
}

float LightProbeGrid3D::getReach(int level) const noexcept {
    const float slack = getLevelCount() > 1 ? getLevelCell(level).getLength() * kLevelSlack : 0.0F;
    return getLevelSize(level).getLength() * 0.5F + std::max(slack, blendDistance);
}

} // namespace haylen::lighting3d
