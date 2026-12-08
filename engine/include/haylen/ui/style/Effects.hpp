#pragma once

#include <optional>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/ui/Style.hpp"

namespace haylen::ui {

// What changes the look of a node and every node inside it together: the opacity from 0 to 1 and the tint, a color or a theme color role that multiplies their colors.
struct Effects {
    std::optional<float> opacity;
    std::optional<Style::Color> tint;

    // Sets every value that the other effects set.
    void apply(const Effects& over) {
        if (over.opacity) {
            opacity = over.opacity;
        }

        if (over.tint) {
            tint = over.tint;
        }
    }
    [[nodiscard]] bool isEmpty() const noexcept {
        return !opacity && !tint;
    }

    static void describe(core::TypeBuilder<Effects>& type) {
        type.name("Effects");
        type.field<&Effects::opacity>("opacity", {.flags = {.inspect = true}});
    }

    friend bool operator==(const Effects&, const Effects&) = default;
};

} // namespace haylen::ui
