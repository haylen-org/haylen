#pragma once

#include "haylen/math/Rect2D.hpp"

namespace haylen::ui {

class Context;

// The places of the two buttons that step a value, at both ends of its control, and of the value between them.
struct StepButtons {
    // The share of the width that the value always keeps, and the room between it and each button.
    struct Options {
        float valueShare = 0.25F;
        float gap = 0.0F;
    };

    math::Rect2D previous;
    math::Rect2D next;
    math::Rect2D value;

    // A button is as wide as a control of the theme is high, or as its own control where that is lower, and gives up width on a control too narrow for both buttons and the share of the value.
    [[nodiscard]] static StepButtons place(const Context& context, const math::Rect2D& bounds, const Options& options);
};

} // namespace haylen::ui
