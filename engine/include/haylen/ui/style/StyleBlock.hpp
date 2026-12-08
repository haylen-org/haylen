#pragma once

#include <cstdint>

#include "haylen/ui/motion/MotionStyle.hpp"
#include "haylen/ui/style/BoxStyle.hpp"
#include "haylen/ui/style/Effects.hpp"
#include "haylen/ui/style/TextStyle.hpp"

namespace haylen::ui {

// The values of a style for one state or condition, or for every case: the box, the text, the effects and the transitions that move them.
struct StyleBlock {
    // What the values a block sets reach once it starts or stops applying: the box, which paints under the node, the text, which the node paints with, the layout and the effects.
    static constexpr std::uint8_t kReachBox = 1U << 0U;
    static constexpr std::uint8_t kReachText = 1U << 1U;
    static constexpr std::uint8_t kReachLayout = 1U << 2U;
    static constexpr std::uint8_t kReachEffects = 1U << 3U;

    BoxStyle box;
    TextStyle text;
    Effects effects;
    MotionStyle motion;

    // Sets every value that the other block sets.
    void apply(const StyleBlock& over) {
        box.apply(over.box);
        text.apply(over.text);
        effects.apply(over.effects);
        motion.apply(over.motion);
    }
    [[nodiscard]] bool isEmpty() const noexcept {
        return box.isEmpty() && text.isEmpty() && effects.isEmpty() && motion.isEmpty();
    }
    [[nodiscard]] std::uint8_t getReach() const noexcept;

    friend bool operator==(const StyleBlock&, const StyleBlock&) = default;
};

} // namespace haylen::ui
