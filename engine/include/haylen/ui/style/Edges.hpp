#pragma once

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Insets.hpp"

namespace haylen::ui {

// The four sides of a padding or a margin in UI units. The start and end sides follow the direction of the node and swap in a right to left interface, unless the sides are physical, where the start is the left side and the end the right one.
struct Edges {
    float top = 0.0F;
    float end = 0.0F;
    float bottom = 0.0F;
    float start = 0.0F;
    bool physical = false;

    [[nodiscard]] static constexpr Edges all(float value) noexcept {
        return {.top = value, .end = value, .bottom = value, .start = value};
    }
    [[nodiscard]] static constexpr Edges symmetric(float horizontal, float vertical) noexcept {
        return {.top = vertical, .end = horizontal, .bottom = vertical, .start = horizontal};
    }

    // Returns the sides on the screen in a direction.
    [[nodiscard]] math::Insets resolve(bool rightToLeft) const noexcept {
        const bool swapped = rightToLeft && !physical;
        return {.left = swapped ? end : start, .top = top, .right = swapped ? start : end, .bottom = bottom};
    }

    static void describe(core::TypeBuilder<Edges>& type) {
        const core::TypeDescriptor::Flags animated{.animate = true, .inspect = true};
        type.name("Edges");
        type.field<&Edges::top>("top", {.flags = animated});
        type.field<&Edges::end>("end", {.flags = animated});
        type.field<&Edges::bottom>("bottom", {.flags = animated});
        type.field<&Edges::start>("start", {.flags = animated});
        type.field<&Edges::physical>("physical", {.flags = {.inspect = true}});
    }

    friend bool operator==(const Edges&, const Edges&) = default;
};

} // namespace haylen::ui
