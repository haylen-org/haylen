#include "3d/gltf/Quantizer3D.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace haylen::gltf {

bool Quantizer3D::isUnitRange(std::span<const float> values) noexcept {
    return std::ranges::all_of(values, [](float value) { return value >= 0.0F && value <= 1.0F; });
}

std::vector<std::int8_t> Quantizer3D::toSignedBytes(std::span<const float> values) {
    std::vector<std::int8_t> bytes;
    bytes.reserve(values.size());
    for (const float value : values) {
        bytes.push_back(static_cast<std::int8_t>(std::lround(std::clamp(value, -1.0F, 1.0F) * 127.0F)));
    }

    return bytes;
}

std::vector<std::uint16_t> Quantizer3D::toShorts(std::span<const float> values) {
    std::vector<std::uint16_t> shorts;
    shorts.reserve(values.size());
    for (const float value : values) {
        shorts.push_back(static_cast<std::uint16_t>(std::lround(std::clamp(value, 0.0F, 1.0F) * 65535.0F)));
    }

    return shorts;
}

// The largest weight of a vertex takes what the rounding of all of them lost.
std::vector<std::uint8_t> Quantizer3D::toWeightBytes(std::span<const float> weights, std::size_t influences) {
    std::vector<std::uint8_t> bytes;
    bytes.reserve(weights.size());
    for (std::size_t vertex = 0; vertex < weights.size(); vertex += influences) {
        int sum = 0;
        for (const float weight : weights.subspan(vertex, influences)) {
            const auto stored = static_cast<int>(std::lround(std::clamp(weight, 0.0F, 1.0F) * 255.0F));
            bytes.push_back(static_cast<std::uint8_t>(stored));
            sum += stored;
        }

        std::uint8_t& largest = *std::ranges::max_element(std::span(bytes).last(influences));
        largest = static_cast<std::uint8_t>(std::clamp(largest + 255 - sum, 0, 255));
    }

    return bytes;
}

std::optional<std::vector<std::uint8_t>> Quantizer3D::toJointBytes(std::span<const std::uint16_t> joints) {
    if (std::ranges::any_of(joints, [](std::uint16_t joint) { return joint > std::numeric_limits<std::uint8_t>::max(); })) {
        return std::nullopt;
    }

    std::vector<std::uint8_t> bytes;
    bytes.reserve(joints.size());
    for (const std::uint16_t joint : joints) {
        bytes.push_back(static_cast<std::uint8_t>(joint));
    }

    return bytes;
}

} // namespace haylen::gltf
