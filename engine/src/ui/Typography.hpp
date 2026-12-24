#pragma once

#include <array>
#include <cstddef>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/ColorRun.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/Style.hpp"
#include "haylen/ui/Alignment.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Theme.hpp"

namespace haylen::ui {

class Context;
class Painter;

// Measures, wraps, shortens and draws text in the font families of the theme, so every component sets text the same way. Text is shaped and ordered for display by the text layout of the engine in the language of the node, where every paragraph reads in the direction of its first strong letter and lines up with the side of the UI its alignment names. Layouts are cached by text and style, and text records into the draw list of a painter.
class Typography final {
  public:
    // The alignments a text property may name, which are those of nodes but the stretch.
    static constexpr std::array<Alignment, 3> kAlignments{Alignment::Start, Alignment::Center, Alignment::End};

    [[nodiscard]] static float getLineHeight(Context& context, Theme::Font font);
    [[nodiscard]] static math::Vec2 measure(Context& context, Theme::Font font, std::string_view text, float wrapWidth = -1.0F);

    // The size of a paragraph whose room is no wider than a width, so a word wider than that breaks between its characters.
    [[nodiscard]] static math::Vec2 measureWithin(Context& context, Theme::Font font, std::string_view text, float width);

    // Draws one line centered vertically in the bounds, shortened with an ellipsis when it does not fit.
    static void drawAligned(Painter& painter, Context& context, Theme::Font font, const math::Rect2D& bounds, math::Color color, std::string_view text, Alignment horizontal);

    // Returns the text when it fits in the width, or else the longest start of it that fits with an ellipsis, which the context keeps until the next frame.
    [[nodiscard]] static std::string_view elide(Context& context, Theme::Font font, std::string_view text, float width);

    [[nodiscard]] static math::Vec2 measureParagraph(Context& context, Theme::Font font, std::string_view text, float width);

    // What a paragraph draws beyond its color: an outline, which keeps light text readable over busy scenes, and a gradient that fills its glyphs.
    struct Paint {
        std::optional<math::Color> outline;
        float outlineWidth = 2.0F;
        std::optional<text::Gradient> gradient{};
    };

    // Draws wrapped lines aligned inside the bounds, where start and end follow the direction of the UI. A scale below 1 draws the text smaller than its font, and a minimum scale below 1 draws lines taller than the bounds smaller, down to that share, until they fit.
    static void drawParagraph(Painter& painter, Context& context, Theme::Font font, const math::Rect2D& bounds, math::Color color, std::string_view text, Alignment horizontal);
    static void drawParagraph(Painter& painter, Context& context, Theme::Font font, const math::Rect2D& bounds, math::Color color, std::string_view text, Alignment horizontal, const Paint& paint, float scale = 1.0F, float minScale = 1.0F);

    // Returns the style that lays text out in a font role of the theme in the language of the node being drawn, where start and end become the sides of the UI they name.
    [[nodiscard]] static text::Style getStyle(Context& context, Theme::Font font, float wrapWidth = -1.0F, text::Alignment align = text::Alignment::Start);
    [[nodiscard]] static std::shared_ptr<const text::Layout> layout(Context& context, Theme::Font font, std::string_view text, const text::Style& style);

    // Draws a layout of the text in the style at the position of the top-left of its block, moved, scaled and tinted by the transforms of the nodes around it.
    static void drawLayout(Painter& painter, Context& context, Theme::Font font, std::string_view text, const text::Style& style, math::Vec2 position, std::span<const text::ColorRun> colors = {});

    // Appends a number with a fixed count of decimals, from 0 to `kMaxDecimals`, to a text that keeps its storage, where a value that rounds to zero has no sign.
    static void appendNumber(std::string& text, double value, int decimals);
    static constexpr int kMaxDecimals = 6;

  private:
    // The longest number that a finite value writes: a sign, the 309 digits of the largest value, the point and the decimals.
    static constexpr std::size_t kNumberSize = std::numeric_limits<double>::max_exponent10 + kMaxDecimals + 4;

    static constexpr std::string_view kEllipsis = "\xE2\x80\xA6";
};

} // namespace haylen::ui
