#include "haylen/ui/style/BoxStyle.hpp"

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
}

bool BoxStyle::hasLayoutValues() const noexcept {
    const bool sized = width || height || minWidth || maxWidth || minHeight || maxHeight;
    const bool bordered = border.top || border.end || border.bottom || border.start;
    return sized || bordered || padding || margin;
}

bool BoxStyle::isEmpty() const noexcept {
    const bool painted = background || border.style || border.dash || border.gap || borderAlign || radius || cornerShape || cornerExponent || shadows || elevation || outline;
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
