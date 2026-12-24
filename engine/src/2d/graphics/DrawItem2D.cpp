#include "2d/graphics/DrawItem2D.hpp"

#include <algorithm>
#include <bit>
#include <limits>

namespace haylen::graphics2d {

// Maps a float to an unsigned integer with the same order, so depths sort as plain integers. The sum with zero makes both zeros one value.
std::uint32_t DrawItem2D::sortableFloat(float value) noexcept {
    const auto bits = std::bit_cast<std::uint32_t>(value + 0.0F);
    return (bits & 0x80000000U) != 0 ? ~bits : bits | 0x80000000U;
}

std::uint64_t DrawItem2D::makeKey(const DrawOrder2D& order, int layerOffset, Renderer2D::SortMode mode, float standingY) noexcept {
    constexpr std::int64_t kLowest = std::numeric_limits<std::int32_t>::min();
    constexpr std::int64_t kHighest = std::numeric_limits<std::int32_t>::max();
    const std::int64_t shifted = std::clamp(static_cast<std::int64_t>(order.layer) + layerOffset, kLowest, kHighest);
    const auto layer = static_cast<std::uint32_t>(shifted - kLowest);

    std::uint32_t inside = 0;
    if (mode == Renderer2D::SortMode::Depth) {
        inside = sortableFloat(order.depth);
    } else if (mode == Renderer2D::SortMode::Y) {
        inside = sortableFloat(standingY + order.sortOffset);
    }

    return (static_cast<std::uint64_t>(layer) << 32U) | inside;
}

} // namespace haylen::graphics2d
