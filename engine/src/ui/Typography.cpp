#include "ui/Typography.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <utility>

#include "haylen/core/Utf8.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/paint/Painter.hpp"

namespace haylen::ui {

// A line of a role is as tall as a line the face of its style lays out at the size of the role.
float Typography::getLineHeight(Context& context, Theme::Font font) {
    const std::shared_ptr<text::FontFamily> family = context.getFontFamily(font);
    const text::FontFamily::Selection face = family->select(context.isFontBold(font), context.isFontItalic(font), false);
    return face.font->getLineHeight(context.getFontSize(font));
}

// Text takes the size of the em square of its role, and lines follow each other by the height of their fonts. Every paragraph reads in the direction of its first strong letter, while start and end line it up with the side of the UI they name. Text in the monospace role lays out as code.
text::Style Typography::getStyle(Context& context, Theme::Font font, float wrapWidth, text::Alignment align) {
    const bool rightToLeft = context.isRightToLeft();
    if (align == text::Alignment::Start || align == text::Alignment::End) {
        align = (align == text::Alignment::Start) != rightToLeft ? text::Alignment::Left : text::Alignment::Right;
    }

    return {.size = context.getFontSize(font), .align = align, .maxWidth = wrapWidth > 0.0F ? wrapWidth : 0.0F, .lineSpacing = 1.0F, .bold = context.isFontBold(font), .italic = context.isFontItalic(font), .direction = text::Direction::Auto, .language = context.getLanguage(), .ligatures = context.hasLigatures(font), .code = font == Theme::Font::Monospace};
}

std::shared_ptr<const text::Layout> Typography::layout(Context& context, Theme::Font font, std::string_view text, const text::Style& style) {
    return context.getFontFamily(font)->layout(text, style);
}

// Widths round up to whole design units, so the sizes a layout adds up and takes apart again stay exact and text drawn at its measured width never wraps. A wrapped paragraph is as wide as its widest line and no narrower than its widest word, so a node too narrow for a word reports the width the word needs, as a text that does not wrap reports its whole width. The height is that of the lines at the width it was offered, where such a word breaks between its characters, so a node that gets no more room holds every line.
math::Vec2 Typography::measure(Context& context, Theme::Font font, std::string_view text, float wrapWidth) {
    if (text.empty()) {
        return {0.0F, getLineHeight(context, font)};
    }

    const std::shared_ptr<const text::Layout> laid = layout(context, font, text, getStyle(context, font, wrapWidth));
    float width = wrapWidth > 0.0F ? laid->minimumWidth : 0.0F;
    for (const text::Layout::Line& line : laid->lines) {
        width = std::max(width, line.box.width);
    }

    return {std::ceil(width), laid->size.y};
}

math::Vec2 Typography::measureWithin(Context& context, Theme::Font font, std::string_view text, float width) {
    const math::Vec2 measured = measure(context, font, text, width);
    return {std::min(measured.x, width), measured.y};
}

// The transforms and the tint of the nodes around the text apply when its draw list replays, and its lines start on whole pixels of the screen there, wherever the node sits and whatever the scale of the UI, so their strokes stay crisp.
void Typography::drawLayout(Painter& painter, Context& context, Theme::Font font, std::string_view text, const text::Style& style, math::Vec2 position, std::span<const text::ColorRun> colors) {
    if (text.empty()) {
        return;
    }

    text::Style snapped = style;
    snapped.pixelSnap = true;
    std::shared_ptr<text::FontFamily> family = context.getFontFamily(font);
    std::shared_ptr<const text::Layout> laid = family->layout(text, snapped);
    painter.drawText(std::move(laid), std::move(family), text, position, snapped, colors);
}

// The longest run of whole characters in reading order that fits with the ellipsis stays, and since shaping may change the width where the text is cut, the run shortens until the result fits.
std::string_view Typography::elide(Context& context, Theme::Font font, std::string_view text, float width) {
    const text::Style style = getStyle(context, font);
    const std::shared_ptr<const text::Layout> full = layout(context, font, text, style);
    if (full->size.x <= width) {
        return text;
    }

    const float ellipsis = layout(context, font, kEllipsis, style)->size.x;
    std::string& shortened = context.getFrameText();
    std::size_t kept = 0;
    float used = 0.0F;
    while (kept < full->characters.size() && used + full->characters[kept].box.width + ellipsis <= width) {
        used += full->characters[kept].box.width;
        ++kept;
    }

    while (true) {
        const std::size_t cut = kept < full->characters.size() ? full->characters[kept].begin : core::Utf8::countCodePoints(text);
        shortened.assign(text.substr(0, core::Utf8::getOffset(text, cut)));
        shortened += kEllipsis;
        if (kept == 0 || layout(context, font, shortened, style)->size.x <= width) {
            return shortened;
        }

        --kept;
    }
}

math::Vec2 Typography::measureParagraph(Context& context, Theme::Font font, std::string_view text, float width) {
    return measure(context, font, text, width);
}

void Typography::drawParagraph(Painter& painter, Context& context, Theme::Font font, const math::Rect2D& bounds, math::Color color, std::string_view text, Alignment horizontal) {
    drawParagraph(painter, context, font, bounds, color, text, horizontal, Paint{});
}

void Typography::drawParagraph(Painter& painter, Context& context, Theme::Font font, const math::Rect2D& bounds, math::Color color, std::string_view text, Alignment horizontal, const Paint& paint, float scale, float minScale) {
    text::Alignment align = text::Alignment::Start;
    if (horizontal == Alignment::Center) {
        align = text::Alignment::Center;
    } else if (horizontal == Alignment::End) {
        align = text::Alignment::End;
    }

    text::Style style = getStyle(context, font, bounds.width, align);
    style.size *= scale;
    if (minScale < 1.0F) {
        style.maxHeight = bounds.height;
        style.minScale = minScale;
    }

    style.color = color;
    if (paint.outline) {
        style.outlineWidth = paint.outlineWidth;
        style.outlineColor = *paint.outline;
    }

    style.gradient = paint.gradient;
    drawLayout(painter, context, font, text, style, bounds.getMin());
}

void Typography::drawAligned(Painter& painter, Context& context, Theme::Font font, const math::Rect2D& bounds, math::Color color, std::string_view text, Alignment horizontal) {
    const std::string_view shown = elide(context, font, text, bounds.width);
    text::Style style = getStyle(context, font);
    style.color = color;
    const math::Vec2 size = layout(context, font, shown, style)->size;
    const math::Vec2 position{context.alignHorizontally(horizontal, bounds.x, bounds.width, size.x), bounds.y + (bounds.height - size.y) * 0.5F};
    drawLayout(painter, context, font, shown, style, position);
}

// A value that rounds to zero shows without a sign, so a slider at a tiny negative value or at -0 reads "0.00" and never "-0.00".
void Typography::appendNumber(std::string& text, double value, int decimals) {
    std::array<char, kNumberSize> digits{};
    const std::to_chars_result written = std::to_chars(digits.data(), digits.data() + digits.size(), value, std::chars_format::fixed, decimals);
    std::string_view number(digits.data(), written.ptr);
    if (number.front() == '-' && number.find_first_not_of("-0.") == std::string_view::npos) {
        number.remove_prefix(1);
    }

    text.append(number);
}

} // namespace haylen::ui
