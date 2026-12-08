#pragma once

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/ui/style/Paint.hpp"

namespace haylen::ui {

// One side of a border: its width in UI units and its paint, a color, a theme color role or a gradient, where a side without a paint takes the theme color `border`.
struct BorderSide {
    float width = 0.0F;
    Paint color{};

    static void describe(core::TypeBuilder<BorderSide>& type) {
        type.name("BorderSide");
        type.field<&BorderSide::width>("width", {.flags = {.animate = true, .inspect = true}});
    }

    friend bool operator==(const BorderSide&, const BorderSide&) = default;
};

} // namespace haylen::ui
