#pragma once

#include <utility>
#include <variant>
#include <vector>

#include "haylen/graphics/Gradient.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Style.hpp"
#include "haylen/ui/Theme.hpp"

namespace haylen::ui {

// What fills a background layer or a border: a color, a theme color role, which takes the color of that role around the node each time it draws, a color of the palette of the theme, a gradient, or the framed image of a theme surface, which a theme without that image leaves out.
class Paint final {
  public:
    // A gradient whose stops are colors or theme color roles, laid over the box. The angle is in radians clockwise from the x axis, and the center and the radius are shares of the box.
    struct Gradient {
        struct Stop {
            float offset = 0.0F;
            Style::Color color = math::Color::black();

            friend bool operator==(const Stop&, const Stop&) = default;
        };

        graphics::Gradient::Kind kind = graphics::Gradient::Kind::Linear;
        float angle = 0.0F;
        math::Vec2 center{0.5F, 0.5F};
        math::Vec2 radius{0.5F, 0.5F};
        std::vector<Stop> stops;

        friend bool operator==(const Gradient&, const Gradient&) = default;
    };

    Paint() = default;
    explicit Paint(math::Color color) : value(color) {}
    explicit Paint(Theme::Color role) : value(role) {}
    explicit Paint(Theme::PaletteColor color) : value(std::move(color)) {}
    explicit Paint(Gradient gradient) : value(std::move(gradient)) {}
    explicit Paint(Theme::Surface surface) : value(surface) {}

    [[nodiscard]] bool isNone() const noexcept {
        return std::holds_alternative<std::monostate>(value);
    }
    [[nodiscard]] const math::Color* findColor() const noexcept {
        return std::get_if<math::Color>(&value);
    }
    [[nodiscard]] const Theme::Color* findRole() const noexcept {
        return std::get_if<Theme::Color>(&value);
    }
    [[nodiscard]] const Theme::PaletteColor* findPaletteColor() const noexcept {
        return std::get_if<Theme::PaletteColor>(&value);
    }
    [[nodiscard]] const Gradient* findGradient() const noexcept {
        return std::get_if<Gradient>(&value);
    }
    [[nodiscard]] const Theme::Surface* findSurface() const noexcept {
        return std::get_if<Theme::Surface>(&value);
    }

    friend bool operator==(const Paint&, const Paint&) = default;

  private:
    std::variant<std::monostate, math::Color, Theme::Color, Theme::PaletteColor, Gradient, Theme::Surface> value;
};

} // namespace haylen::ui
