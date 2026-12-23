#include "3d/graphics/PointPacker3D.hpp"

#include <algorithm>
#include <cmath>

namespace haylen::graphics3d {

// A comparison with a value that is no number fails, so such a value takes the first step.
std::uint32_t PointPacker3D::toStep(float share, float steps) noexcept {
    return share > 0.0F ? static_cast<std::uint32_t>(std::lround(std::min(share, 1.0F) * steps)) : 0U;
}

// The four corners of the square fold to the same direction, so the corner that tells a point without a normal has another one to stand in for it.
std::array<std::uint8_t, 2> PointPacker3D::foldNormal(math::Vec3 normal) noexcept {
    const float sum = std::abs(normal.x) + std::abs(normal.y) + std::abs(normal.z);
    if (!(sum > 0.0F) || !std::isfinite(sum)) {
        return {0, 0};
    }

    float across = normal.x / sum;
    float up = normal.y / sum;
    if (normal.z < 0.0F) {
        const float folded = (1.0F - std::abs(up)) * (across >= 0.0F ? 1.0F : -1.0F);
        up = (1.0F - std::abs(across)) * (up >= 0.0F ? 1.0F : -1.0F);
        across = folded;
    }

    const std::array<std::uint8_t, 2> made{static_cast<std::uint8_t>(std::lround(kMiddle + across * kMiddle)), static_cast<std::uint8_t>(std::lround(kMiddle + up * kMiddle))};
    constexpr std::uint8_t kLast = 254;
    return made[0] == 0 && made[1] == 0 ? std::array{kLast, kLast} : made;
}

void PointPacker3D::pack(const PointOctree3D::Node& node, std::span<const math::Vec3> points, std::span<const math::Color> colors, std::span<const math::Vec3> normals, std::span<std::uint8_t> into) noexcept {
    for (std::size_t index = 0; index < points.size(); ++index) {
        const std::span<std::uint8_t> packed = into.subspan(index * kPointBytes, kPointBytes);
        const math::Vec3 share = (points[index] - node.corner) / node.size;
        const std::array<std::uint32_t, 3> places{toStep(share.x, kSteps), toStep(share.y, kSteps), toStep(share.z, kSteps)};
        for (std::size_t axis = 0; axis < places.size(); ++axis) {
            packed[axis * 2] = static_cast<std::uint8_t>(places[axis] >> 8U);
            packed[axis * 2 + 1] = static_cast<std::uint8_t>(places[axis] & 0xFFU);
        }

        const std::array<std::uint8_t, 2> normal = normals.empty() ? std::array<std::uint8_t, 2>{} : foldNormal(normals[index]);
        std::ranges::copy(normal, packed.begin() + 6);
        const math::Color color = colors.empty() ? math::Color::white() : colors[index];
        const std::array<float, 4> channels{color.r, color.g, color.b, color.a};
        std::ranges::transform(channels, packed.begin() + 8, [](float channel) { return static_cast<std::uint8_t>(toStep(channel, kColorSteps)); });
    }
}

math::Vec3 PointPacker3D::getPlace(const Packed& packed) noexcept {
    const auto read = [&packed](std::size_t axis) { return static_cast<float>(packed[axis * 2] << 8U | packed[axis * 2 + 1]) / kSteps; };
    return {read(0), read(1), read(2)};
}

} // namespace haylen::graphics3d
