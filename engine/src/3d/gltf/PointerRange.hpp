#pragma once

#include <cstddef>
#include <limits>
#include <optional>
#include <span>
#include <string_view>

#include "haylen/3d/gltf/AnimationPointer.hpp"

namespace haylen::gltf {

// The values that a property of a material takes, which the keys of a clip hold, while the curve between two of them may pass either end. The words follow "must" in a sentence, such as "lie from 0 to 1".
struct PointerRange {
    float min = -std::numeric_limits<float>::infinity();
    float max = std::numeric_limits<float>::infinity();
    std::string_view words{};

    // The range of a property of a material, or nothing for one that takes every finite value, such as the scale of a normal map.
    [[nodiscard]] static std::optional<PointerRange> find(AnimationPointer::Property property) noexcept;

    void clamp(std::span<float> values) const noexcept;

    // The first of the values of the keys that lies outside the range, or nothing. A cubic spline holds each value between its two tangents, which take any number.
    [[nodiscard]] std::optional<float> findOutside(std::span<const float> values, std::size_t components, bool cubicSpline) const noexcept;
};

} // namespace haylen::gltf
