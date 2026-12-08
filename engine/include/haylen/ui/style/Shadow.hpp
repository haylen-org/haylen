#pragma once

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/ui/Style.hpp"
#include "haylen/ui/Theme.hpp"

namespace haylen::ui {

// A shadow of a box in UI units: an outer one falls under the box, moved by its offset and grown by its spread, and an inset one falls inside the border over the background, each blurred by its blur. Its color is a color or a theme color role, the theme `shadow` color by default.
struct Shadow {
    float x = 0.0F;
    float y = 0.0F;
    float blur = 0.0F;
    float spread = 0.0F;
    Style::Color color = Theme::Color::Shadow;
    bool inset = false;

    static void describe(core::TypeBuilder<Shadow>& type) {
        const core::TypeDescriptor::Flags animated{.animate = true, .inspect = true};
        type.name("Shadow");
        type.field<&Shadow::x>("x", {.flags = animated});
        type.field<&Shadow::y>("y", {.flags = animated});
        type.field<&Shadow::blur>("blur", {.flags = animated});
        type.field<&Shadow::spread>("spread", {.flags = animated});
        type.field<&Shadow::inset>("inset", {.flags = {.inspect = true}});
    }

    friend bool operator==(const Shadow&, const Shadow&) = default;
};

} // namespace haylen::ui
