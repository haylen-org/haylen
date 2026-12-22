#pragma once

#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/ui/Style.hpp"

namespace haylen::ui {

// A value of the style that a kind of the app or of a plugin declares for itself, such as the color of the needle of a gauge or the width of its track, which the styles of the kind, its variants, the component styles of the theme, the classes and the node set under `properties` for the node and for each part, in every state and condition. A style that sets none gives it its initial value.
struct StyleProperty {
    // A color, which may name a role or a color of the palette of the theme, or a number.
    using Value = std::variant<Style::Color, float>;

    // The value of the property that the style of a node resolves for one state, in the type of the property.
    struct Resolved {
        math::Color color = math::Color::transparent();
        float number = 0.0F;
    };

    // Reads the style properties that a kind declares, a map from the name of each to its initial value, a color as the styles write it or a number, or null for none. Throws `std::invalid_argument` with a sentence that names the kind.
    [[nodiscard]] static std::vector<StyleProperty> readAll(const core::Json& declared, std::string_view kind);

    std::string name;
    Value initial;

    [[nodiscard]] bool isColor() const noexcept {
        return std::holds_alternative<Style::Color>(initial);
    }
};

} // namespace haylen::ui
