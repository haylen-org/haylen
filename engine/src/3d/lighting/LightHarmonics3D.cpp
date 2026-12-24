#include "haylen/3d/lighting/LightHarmonics3D.hpp"

#include <algorithm>
#include <stdexcept>

#include "haylen/math/Mat3.hpp"

namespace haylen::lighting3d {

std::vector<LightHarmonics3D> LightHarmonics3D::read(std::span<const float> numbers) {
    if (numbers.size() % kNumbers != 0) {
        throw std::invalid_argument("A buffer of the light of probes holds 27 numbers for each probe, three for each of its nine harmonics.");
    }

    std::vector<LightHarmonics3D> light(numbers.size() / kNumbers);
    for (std::size_t color = 0; color < numbers.size() / 3; ++color) {
        light[color / kCount].colors[color % kCount] = {numbers[color * 3], numbers[color * 3 + 1], numbers[color * 3 + 2]};
    }

    return light;
}

void LightHarmonics3D::write(std::span<const LightHarmonics3D> light, std::span<float> numbers) {
    if (numbers.size() != light.size() * kNumbers) {
        throw std::invalid_argument("A buffer of the light of probes holds 27 numbers for each probe, three for each of its nine harmonics.");
    }

    for (std::size_t color = 0; color < light.size() * kCount; ++color) {
        const math::Vec3 value = light[color / kCount].colors[color % kCount];
        numbers[color * 3] = value.x;
        numbers[color * 3 + 1] = value.y;
        numbers[color * 3 + 2] = value.z;
    }
}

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

// The second band of a channel is the quadratic form of a symmetric matrix without a trace, which turns as a matrix does.
LightHarmonics3D LightHarmonics3D::getRotated(const math::Quat& rotation) const noexcept {
    constexpr float kCross = 1.092548F;
    constexpr float kHeight = 0.315392F;
    constexpr float kSides = 0.546274F;
    const math::Mat3 turn = math::Mat3::fromColumns(rotation.rotate({1.0F, 0.0F, 0.0F}), rotation.rotate({0.0F, 1.0F, 0.0F}), rotation.rotate({0.0F, 0.0F, 1.0F}));
    LightHarmonics3D turned;
    turned.colors[0] = colors[0];
    for (const auto channel : {&math::Vec3::x, &math::Vec3::y, &math::Vec3::z}) {
        const math::Vec3 slope = turn * math::Vec3{colors[3].*channel, colors[1].*channel, colors[2].*channel};
        turned.colors[3].*channel = slope.x;
        turned.colors[1].*channel = slope.y;
        turned.colors[2].*channel = slope.z;

        const float xy = colors[4].*channel * kCross * 0.5F;
        const float yz = colors[5].*channel * kCross * 0.5F;
        const float height = colors[6].*channel * kHeight;
        const float xz = colors[7].*channel * kCross * 0.5F;
        const float sides = colors[8].*channel * kSides;
        const math::Mat3 form = math::Mat3::fromColumns({sides - height, xy, xz}, {xy, -sides - height, yz}, {xz, yz, 2.0F * height});
        const math::Mat3 found = turn * form * turn.getTransposed();
        turned.colors[4].*channel = found.get(0, 1) * 2.0F / kCross;
        turned.colors[5].*channel = found.get(1, 2) * 2.0F / kCross;
        turned.colors[6].*channel = found.get(2, 2) * 0.5F / kHeight;
        turned.colors[7].*channel = found.get(0, 2) * 2.0F / kCross;
        turned.colors[8].*channel = (found.get(0, 0) - found.get(1, 1)) * 0.5F / kSides;
    }

    return turned;
}

bool LightHarmonics3D::isFinite() const noexcept {
    return std::ranges::all_of(colors, [](math::Vec3 color) { return color.isFinite(); });
}

} // namespace haylen::lighting3d
