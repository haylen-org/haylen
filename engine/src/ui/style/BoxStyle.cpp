#include "haylen/ui/style/BoxStyle.hpp"

#include <algorithm>
#include <utility>

#include "haylen/ui/Context.hpp"

namespace haylen::ui {

void BoxStyle::apply(const BoxStyle& over) {
    overwrite(background, over.background);
    overwrite(border.top, over.border.top);
    overwrite(border.end, over.border.end);
    overwrite(border.bottom, over.border.bottom);
    overwrite(border.start, over.border.start);
    overwrite(border.style, over.border.style);
    overwrite(border.dash, over.border.dash);
    overwrite(border.gap, over.border.gap);
    overwrite(borderAlign, over.borderAlign);
    overwrite(radius, over.radius);
    overwrite(cornerShape, over.cornerShape);
    overwrite(cornerExponent, over.cornerExponent);
    overwrite(polygon, over.polygon);
    overwrite(shadows, over.shadows);
    overwrite(elevation, over.elevation);
    overwrite(outline, over.outline);
    overwrite(padding, over.padding);
    overwrite(margin, over.margin);
    overwrite(width, over.width);
    overwrite(height, over.height);
    overwrite(minWidth, over.minWidth);
    overwrite(maxWidth, over.maxWidth);
    overwrite(minHeight, over.minHeight);
    overwrite(maxHeight, over.maxHeight);
    if (over.padding) {
        overwriteTokens(over, Slot::PaddingTop, Slot::PaddingStart);
    }

    if (over.margin) {
        overwriteTokens(over, Slot::MarginTop, Slot::MarginStart);
    }

    if (over.radius) {
        overwriteTokens(over, Slot::RadiusTopStart, Slot::RadiusBottomStart);
    }

    const std::array<std::pair<const std::optional<float>*, Slot>, 6> sizes{{{&over.width, Slot::Width}, {&over.height, Slot::Height}, {&over.minWidth, Slot::MinWidth}, {&over.maxWidth, Slot::MaxWidth}, {&over.minHeight, Slot::MinHeight}, {&over.maxHeight, Slot::MaxHeight}}};
    for (const auto& [size, slot] : sizes) {
        if (*size) {
            overwriteTokens(over, slot, slot);
        }
    }
}

void BoxStyle::resolveTokens(const Context& context) {
    if (padding) {
        resolveEdges(context, *padding, Slot::PaddingTop);
    }

    if (margin) {
        resolveEdges(context, *margin, Slot::MarginTop);
    }

    const std::array<std::pair<std::optional<float>*, Slot>, 6> sizes{{{&width, Slot::Width}, {&height, Slot::Height}, {&minWidth, Slot::MinWidth}, {&maxWidth, Slot::MaxWidth}, {&minHeight, Slot::MinHeight}, {&maxHeight, Slot::MaxHeight}}};
    for (const auto& [size, slot] : sizes) {
        if (const std::optional<Theme::Length> token = tokens[static_cast<std::size_t>(slot)]) {
            *size = context.getLength(*token);
        }
    }

    if (!radius) {
        return;
    }

    const std::array<Corners::Corner*, 4> corners{&radius->topStart, &radius->topEnd, &radius->bottomEnd, &radius->bottomStart};
    for (std::size_t index = 0; index < corners.size(); ++index) {
        if (const std::optional<Theme::Length> token = tokens[static_cast<std::size_t>(Slot::RadiusTopStart) + index]) {
            *corners[index] = Corners::Corner::of(context.getLength(*token));
        }
    }
}

bool BoxStyle::hasTokens() const noexcept {
    return std::ranges::any_of(tokens, [](const std::optional<Theme::Length>& token) { return token.has_value(); });
}

void BoxStyle::resolveEdges(const Context& context, Edges& edges, Slot first) const {
    const std::array<float*, 4> sides{&edges.top, &edges.end, &edges.bottom, &edges.start};
    for (std::size_t index = 0; index < sides.size(); ++index) {
        if (const std::optional<Theme::Length> token = tokens[static_cast<std::size_t>(first) + index]) {
            *sides[index] = context.getLength(*token);
        }
    }
}

void BoxStyle::overwriteTokens(const BoxStyle& over, Slot first, Slot last) {
    for (auto index = static_cast<std::size_t>(first); index <= static_cast<std::size_t>(last); ++index) {
        tokens[index] = over.tokens[index];
    }
}

bool BoxStyle::hasLayoutValues() const noexcept {
    const bool sized = width || height || minWidth || maxWidth || minHeight || maxHeight;
    const bool bordered = border.top || border.end || border.bottom || border.start;
    return sized || bordered || padding || margin;
}

bool BoxStyle::isEmpty() const noexcept {
    const bool painted = background || border.style || border.dash || border.gap || borderAlign || radius || cornerShape || cornerExponent || polygon || shadows || elevation || outline;
    return !painted && !hasLayoutValues();
}

void BoxStyle::describe(core::TypeBuilder<BoxStyle>& type) {
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    type.name("BoxStyle");
    type.field<&BoxStyle::elevation>("elevation", {.flags = inspected});
    type.field<&BoxStyle::cornerExponent>("cornerExponent", {.flags = inspected});
    type.field<&BoxStyle::width>("width", {.flags = inspected});
    type.field<&BoxStyle::height>("height", {.flags = inspected});
    type.field<&BoxStyle::minWidth>("minWidth", {.flags = inspected});
    type.field<&BoxStyle::maxWidth>("maxWidth", {.flags = inspected});
    type.field<&BoxStyle::minHeight>("minHeight", {.flags = inspected});
    type.field<&BoxStyle::maxHeight>("maxHeight", {.flags = inspected});
}

} // namespace haylen::ui
