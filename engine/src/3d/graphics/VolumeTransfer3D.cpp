#include "3d/graphics/VolumeTransfer3D.hpp"

#include <algorithm>
#include <cmath>

#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

math::Vec4 VolumeTransfer3D::blend(std::span<const Volume3D::TransferPoint> points, float place) noexcept {
    const auto toVector = [](math::Color color) { return math::Vec4{color.r, color.g, color.b, color.a}; };
    const auto after = std::ranges::upper_bound(points, place, {}, &Volume3D::TransferPoint::value);
    if (after == points.begin() || after == points.end()) {
        return toVector((after == points.begin() ? points.front() : points.back()).color.getLinear());
    }

    const Volume3D::TransferPoint& from = *(after - 1);
    const math::Vec4 first = toVector(from.color.getLinear());
    const math::Vec4 second = toVector(after->color.getLinear());
    return first + (second - first) * ((place - from.value) / (after->value - from.value));
}

void VolumeTransfer3D::build(std::span<const Volume3D::TransferPoint> points) {
    for (std::size_t column = 0; column < kColumns; ++column) {
        const math::Vec4 color = blend(points, static_cast<float>(column) / kLastColumn);
        texels[column] = {color.x * color.w, color.y * color.w, color.z * color.w, color.w};
        shown[column + 1] = shown[column] + (color.w > 0.0F ? 1 : 0);
    }

    // The table is a line between two columns, so half of their sum is its exact integral.
    texels[kColumns] = {};
    for (std::size_t column = 1; column < kColumns; ++column) {
        texels[kColumns + column] = texels[kColumns + column - 1] + (texels[column - 1] + texels[column]) * (0.5F / kLastColumn);
    }
}

math::Vec4 VolumeTransfer3D::look(float place) const noexcept {
    const float held = std::clamp(place, 0.0F, 1.0F) * kLastColumn;
    const std::size_t column = std::min(static_cast<std::size_t>(held), kColumns - 2);
    return texels[column] + (texels[column + 1] - texels[column]) * (held - static_cast<float>(column));
}

math::Vec4 VolumeTransfer3D::integrate(float place) const noexcept {
    const float held = std::clamp(place, 0.0F, 1.0F);
    const std::size_t column = std::min(static_cast<std::size_t>(held * kLastColumn), kColumns - 2);
    const float share = held * kLastColumn - static_cast<float>(column);
    const math::Vec4 color = look(held);
    return texels[kColumns + column] + (texels[column] + color) * (share * 0.5F / kLastColumn) + color * (place - held);
}

// The difference of the integrals loses its digits between two places that lie close together, where the transfer is a line.
math::Vec4 VolumeTransfer3D::average(float from, float to) const noexcept {
    constexpr float kClose = 1.0e-3F;
    const float change = to - from;
    return std::abs(change) > kClose ? (integrate(to) - integrate(from)) * (1.0F / change) : (look(from) + look(to)) * 0.5F;
}

bool VolumeTransfer3D::isShowing(math::FloatRange places) const noexcept {
    const auto first = static_cast<std::size_t>(std::floor(std::clamp(places.min, 0.0F, 1.0F) * kLastColumn));
    const auto last = static_cast<std::size_t>(std::ceil(std::clamp(places.max, 0.0F, 1.0F) * kLastColumn));
    return shown[last + 1] > shown[first];
}

} // namespace haylen::graphics3d
