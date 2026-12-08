#pragma once

#include <optional>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Style.hpp"

namespace haylen::ui {

// What changes the look of a node and every node inside it together: the opacity from 0 to 1, the tint, a color or a theme color role that multiplies their colors, and the transform, a move in UI units and a scale around the center of the node, which changes only how they look and never where the layout places them or where they take the pointer.
struct Effects {
    std::optional<float> opacity;
    std::optional<Style::Color> tint;
    std::optional<math::Vec2> translate;
    std::optional<math::Vec2> scale;

    // Sets every value that the other effects set.
    void apply(const Effects& over) {
        if (over.opacity) {
            opacity = over.opacity;
        }

        if (over.tint) {
            tint = over.tint;
        }

        if (over.translate) {
            translate = over.translate;
        }

        if (over.scale) {
            scale = over.scale;
        }
    }
    [[nodiscard]] bool isEmpty() const noexcept {
        return !opacity && !tint && !translate && !scale;
    }

    static void describe(core::TypeBuilder<Effects>& type) {
        type.name("Effects");
        type.field<&Effects::opacity>("opacity", {.flags = {.inspect = true}});
    }

    friend bool operator==(const Effects&, const Effects&) = default;
};

} // namespace haylen::ui
