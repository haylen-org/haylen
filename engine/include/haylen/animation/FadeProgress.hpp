#pragma once

#include <algorithm>
#include <bit>
#include <cstdint>

#include "haylen/animation/StateGraph.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/math/Easing.hpp"

namespace haylen::animation {

// A crossfade that goes on: how the clip that enters takes over from the one that leaves, and the seconds that went by since it started.
struct FadeProgress {
    StateGraph::Fade fade{};
    float elapsed = 0.0F;

    // The share of the clip that enters, along the curve of the fade.
    [[nodiscard]] float getMix() const noexcept {
        return fade.seconds > 0.0F ? math::Easing::apply(fade.curve, std::min(1.0F, elapsed / fade.seconds)) : 1.0F;
    }

    [[nodiscard]] bool isOver() const noexcept {
        return elapsed >= fade.seconds;
    }

    void mix(core::Fnv1a<std::uint64_t>& hash) const noexcept {
        hash.mix(std::bit_cast<std::uint32_t>(elapsed));
        hash.mix(std::bit_cast<std::uint32_t>(fade.seconds));
        hash.mix(static_cast<std::uint64_t>(fade.curve));
        hash.mix(fade.sync ? 1U : 0U);
    }
};

} // namespace haylen::animation
