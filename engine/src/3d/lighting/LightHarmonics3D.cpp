#include "haylen/3d/lighting/LightHarmonics3D.hpp"

#include <algorithm>

namespace haylen::lighting3d {

std::array<float, LightHarmonics3D::kCount> LightHarmonics3D::getBasis(math::Vec3 direction) noexcept {
    const auto [x, y, z] = direction;
    return {0.282095F, 0.488603F * y, 0.488603F * z, 0.488603F * x, 1.092548F * x * y, 1.092548F * y * z, 0.315392F * (3.0F * z * z - 1.0F), 1.092548F * x * z, 0.546274F * (x * x - y * y)};
}

void LightHarmonics3D::addLight(math::Vec3 direction, math::Vec3 radiance, float solidAngle) noexcept {
    const std::array<float, kCount> basis = getBasis(direction);
    for (std::size_t index = 0; index < kCount; ++index) {
        colors[index] += radiance * (basis[index] * solidAngle);
    }
}

math::Vec3 LightHarmonics3D::getIlluminance(math::Vec3 normal) const noexcept {
    const std::array<float, kCount> basis = getBasis(normal);
    math::Vec3 light;
    for (std::size_t index = 0; index < kCount; ++index) {
        light += colors[index] * (basis[index] * kIlluminance[index]);
    }

    return {std::max(light.x, 0.0F), std::max(light.y, 0.0F), std::max(light.z, 0.0F)};
}

void LightHarmonics3D::add(const LightHarmonics3D& other, float share) noexcept {
    for (std::size_t index = 0; index < kCount; ++index) {
        colors[index] += other.colors[index] * share;
    }
}

bool LightHarmonics3D::isFinite() const noexcept {
    return std::ranges::all_of(colors, [](math::Vec3 color) { return color.isFinite(); });
}

} // namespace haylen::lighting3d
