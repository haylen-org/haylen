#include "ui/components/containers/Linear.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

#include "haylen/math/Insets.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"

namespace haylen::ui {

math::Insets Linear::getContentPadding(Context& context) const {
    return getStylePadding() + getPadding(context);
}

math::Insets Linear::getPadding(Context& context) const {
    return padding.resolve(context.isRightToLeft());
}

float Linear::getGap(Context& context) const {
    return gap.value_or(context.getMetric(Theme::Metric::ItemSpacing));
}

float Linear::getLineGap(Context& context) const {
    return lineGap.value_or(getGap(context));
}

Alignment Linear::getChildAlignment(const Component& child) const noexcept {
    if (child.getCommon().align) {
        return *child.getCommon().align;
    }

    if (alignItems) {
        return *alignItems;
    }

    return horizontal ? child.getRowAlignment() : child.getAlignment();
}

// A column takes the alignment by baseline as its start, since its children share no line.
bool Linear::isBaselineAligned(const Component& child) const noexcept {
    return horizontal && getChildAlignment(child) == Alignment::Baseline;
}

// A child takes no more than the whole width of the container unless its own width asks for it, so a word wider than a row breaks inside the row instead of running out of it.
float Linear::measureLength(LayoutContext& layout, Component& child, float width) const {
    const math::Vec2 measured = child.measureWithin(layout, width);
    return horizontal ? measured.x : measured.y;
}

float Linear::boundLength(const Component& child, float length) const noexcept {
    return horizontal ? child.boundWidth(length) : child.boundHeight(length);
}

// A child of a row that grows draws at the width it grows to, whatever its own `width`, so its content measures there. Its own width only says how much room it asks for in a row that takes the size of its content.
math::Vec2 Linear::measureGrown(LayoutContext& layout, Component& child, float width) const {
    if (!horizontal || child.getCommon().grow <= 0.0F || !child.getFixedWidth()) {
        return child.measure(layout, Constraints::forWidth(width));
    }

    const float height = child.measure(layout, Constraints::forExactWidth(width)).y;
    return {child.clampWidth(width), height};
}

// A column reports the baseline of its first child, and a row the baseline that its children align by. A column wraps only at a height it knows, the height its parent offers or its own, and measures as one line without one.
math::Vec2 Linear::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const math::Insets insets = getPadding(context);
    const float inner = std::max(0.0F, constraints.getAvailableWidth() - insets.getHorizontal());
    if (wrap && (horizontal || constraints.isHeightBounded())) {
        const float innerHeight = std::max(0.0F, constraints.getAvailableHeight() - insets.getVertical());
        const math::Vec2 wrapped = measureWrapped(layout, inner, innerHeight);
        if (!lineStarts.empty() && horizontal) {
            if (const std::optional<float> ascent = measureAscent(layout, 0, getLineEnd(0))) {
                reportBaseline(insets.top + *ascent);
            }
        }

        if (!slots.empty() && !horizontal && slots.front().child->getBaseline()) {
            reportBaseline(insets.top + *slots.front().child->getBaseline());
        }

        return {wrapped.x + insets.getHorizontal(), wrapped.y + insets.getVertical()};
    }

    auto visible = getLayoutChildren();
    const auto count = static_cast<float>(std::ranges::distance(visible));
    float length = count > 0.0F ? getGap(context) * (count - 1.0F) : 0.0F;
    float breadth = 0.0F;
    float growth = 0.0F;
    std::optional<float> ascent;
    float descent = 0.0F;
    bool first = true;
    for (Component* child : visible) {
        const bool leading = std::exchange(first, false);
        if (child->getCommon().grow > 0.0F) {
            growth += child->getCommon().grow;
            continue;
        }

        const math::Vec2 measured = child->measure(layout, Constraints::forWidth(inner));
        length += horizontal ? measured.x : measured.y;
        breadth = std::max(breadth, horizontal ? measured.y : measured.x);

        if (leading && !horizontal && child->getBaseline()) {
            reportBaseline(insets.top + *child->getBaseline());
        }

        if (isBaselineAligned(*child)) {
            const float above = child->getBaseline().value_or(measured.y);
            ascent = std::max(ascent.value_or(0.0F), above);
            descent = std::max(descent, measured.y - above);
        }
    }

    // Growing children measure last. A row gives each one its share of the width the others leave, the width it draws at, so text that wraps there reports every line. They grow from nothing when they draw, so a container of their own size takes the room whose split by grow factors still fits each one.
    const float free = std::max(0.0F, inner - length);
    float share = 0.0F;
    for (Component* child : visible) {
        const float factor = child->getCommon().grow;
        if (factor <= 0.0F) {
            continue;
        }

        const float width = horizontal ? free * factor / growth : inner;
        const math::Vec2 measured = measureGrown(layout, *child, width);
        share = std::max(share, (horizontal ? measured.x : measured.y) / factor);
        breadth = std::max(breadth, horizontal ? measured.y : measured.x);

        if (isBaselineAligned(*child)) {
            const float above = child->getBaseline().value_or(measured.y);
            ascent = std::max(ascent.value_or(0.0F), above);
            descent = std::max(descent, measured.y - above);
        }
    }

    // The first child of a column that grows has its baseline only once the others are measured.
    if (!horizontal && !visible.empty()) {
        Component& leading = **visible.begin();
        if (leading.getCommon().grow > 0.0F && leading.getBaseline()) {
            reportBaseline(insets.top + *leading.getBaseline());
        }
    }

    if (ascent) {
        breadth = std::max(breadth, *ascent + descent);
        reportBaseline(insets.top + *ascent);
    }

    length += share * growth;
    return horizontal ? math::Vec2{length + insets.getHorizontal(), breadth + insets.getVertical()} : math::Vec2{breadth + insets.getHorizontal(), length + insets.getVertical()};
}

// A line is as long as the natural lengths of its children, and the lines lie across the container one after the other, below each other in a row and beside each other in a column.
math::Vec2 Linear::measureWrapped(LayoutContext& layout, float width, float height) {
    Context& context = layout.getContext();
    breakLines(layout, horizontal ? width : height, width);
    const float spacing = getGap(context);
    float length = 0.0F;
    float breadth = 0.0F;
    for (std::size_t line = 0; line < lineStarts.size(); ++line) {
        const std::size_t first = lineStarts[line];
        const std::size_t last = getLineEnd(line);
        float used = spacing * static_cast<float>(last - first - 1);
        for (std::size_t index = first; index < last; ++index) {
            used += measureTaken(layout, slots[index], width);
        }

        length = std::max(length, used);
        breadth += measureLine(layout, first, last, width) + (line > 0 ? getLineGap(context) : 0.0F);
    }

    return horizontal ? math::Vec2{length, breadth} : math::Vec2{breadth, length};
}

// Lines take children while they fit and the line has room for another under `maxItemsPerLine`, a child that grows at its minimum length and every other child at its natural length, and a child longer than the whole container takes a line of its own. In a row, a child also starts a line of its own when joining would leave a child that grows on the line too narrow to show its content whole, such as a title that grows with the text size of the system, unless its own content is wider than the whole row, which no line shows whole. The children that grow then share the room their line leaves.
void Linear::breakLines(LayoutContext& layout, float available, float width) {
    slots.clear();
    lineStarts.clear();
    const float spacing = getGap(layout.getContext());
    float used = 0.0F;
    for (Component* child : getLayoutChildren()) {
        const bool growing = child->getCommon().grow > 0.0F;
        const float margin = horizontal ? child->getCommon().margin.getHorizontal() : child->getCommon().margin.getVertical();
        const float length = growing ? boundLength(*child, margin) : measureLength(layout, *child, width);
        const bool fits = !slots.empty() && hasRoom(slots.size() - lineStarts.back()) && used + spacing + length <= available;
        slots.push_back({.child = child, .base = length, .length = length, .growing = growing});

        if (fits && (!horizontal || showsContent(layout, lineStarts.back(), slots.size(), available, spacing))) {
            used += spacing + length;
            continue;
        }

        lineStarts.push_back(slots.size() - 1);
        used = length;
    }

    for (std::size_t line = 0; line < lineStarts.size(); ++line) {
        grow(lineStarts[line], getLineEnd(line), available, spacing);
    }
}

bool Linear::hasRoom(std::size_t taken) const noexcept {
    return maxItemsPerLine <= 0 || taken < static_cast<std::size_t>(maxItemsPerLine);
}

// Whether every child that grows on a line shows its content whole at the length it grows to there, leaving out a child whose content is wider than the whole row.
bool Linear::showsContent(LayoutContext& layout, std::size_t first, std::size_t last, float available, float spacing) {
    grow(first, last, available, spacing);
    for (std::size_t index = first; index < last; ++index) {
        Component& child = *slots[index].child;
        if (child.getCommon().grow > 0.0F && !fitsContent(layout, child, slots[index].length) && fitsContent(layout, child, available)) {
            return false;
        }
    }

    return true;
}

// A child measured narrower than its content reports the width its content takes, so its content shows whole at a width when it measures no wider.
bool Linear::fitsContent(LayoutContext& layout, Component& child, float width) const {
    return measureGrown(layout, child, width).x <= width + kFitSlack;
}

// A child that grows counts the length its content takes at the length it grows to, the width its text wraps at in a row and the height its content takes in a column.
float Linear::measureTaken(LayoutContext& layout, const Slot& slot, float width) const {
    if (slot.child->getCommon().grow <= 0.0F) {
        return slot.length;
    }

    const math::Vec2 measured = measureGrown(layout, *slot.child, horizontal ? slot.length : width);
    return horizontal ? measured.x : measured.y;
}

float Linear::measureLine(LayoutContext& layout, std::size_t first, std::size_t last, float width) const {
    if (!horizontal) {
        float widest = 0.0F;
        for (std::size_t index = first; index < last; ++index) {
            widest = std::max(widest, slots[index].child->measureWithin(layout, width).x);
        }

        return widest;
    }

    float height = 0.0F;
    float descent = 0.0F;
    for (std::size_t index = first; index < last; ++index) {
        Component& child = *slots[index].child;
        const float measured = measureGrown(layout, child, slots[index].length).y;
        height = std::max(height, measured);
        if (isBaselineAligned(child)) {
            descent = std::max(descent, measured - child.getBaseline().value_or(measured));
        }
    }

    const std::optional<float> ascent = measureAscent(layout, first, last);
    return ascent ? std::max(height, *ascent + descent) : height;
}

std::optional<float> Linear::measureAscent(LayoutContext& layout, std::size_t first, std::size_t last) const {
    std::optional<float> ascent;
    for (std::size_t index = first; index < last; ++index) {
        Component& child = *slots[index].child;
        if (!isBaselineAligned(child)) {
            continue;
        }

        const float measured = measureGrown(layout, child, slots[index].length).y;
        ascent = std::max(ascent.value_or(0.0F), child.getBaseline().value_or(measured));
    }

    return ascent;
}

std::size_t Linear::getLineEnd(std::size_t line) const noexcept {
    return line + 1 < lineStarts.size() ? lineStarts[line + 1] : slots.size();
}

// Growing children share the free length by their factors from the length they start from, every time from the start, so a line that grows again takes the same lengths, and a child that its minimum or maximum size stops keeps that size and leaves the rest to the others. While the minimum sizes take more than the maximum sizes give back, only the children at their minimum stop, and the other way around, since the children that stay share another length then and may no longer reach their bound.
void Linear::grow(std::size_t first, std::size_t last, float available, float spacing) {
    for (std::size_t index = first; index < last; ++index) {
        Slot& slot = slots[index];
        slot.growing = slot.child->getCommon().grow > 0.0F;
        if (slot.growing) {
            slot.length = slot.base;
        }
    }

    while (true) {
        float used = spacing * static_cast<float>(last - first - 1);
        float growth = 0.0F;
        for (std::size_t index = first; index < last; ++index) {
            const Slot& slot = slots[index];
            used += slot.growing ? slot.base : slot.length;
            growth += slot.growing ? slot.child->getCommon().grow : 0.0F;
        }

        if (growth <= 0.0F) {
            return;
        }

        const float free = std::max(0.0F, available - used);
        float excess = 0.0F;
        for (std::size_t index = first; index < last; ++index) {
            Slot& slot = slots[index];
            if (!slot.growing) {
                continue;
            }

            slot.length = slot.base + free * slot.child->getCommon().grow / growth;
            excess += boundLength(*slot.child, slot.length) - slot.length;
        }

        bool bounded = false;
        for (std::size_t index = first; index < last; ++index) {
            Slot& slot = slots[index];
            const float allowed = slot.growing ? boundLength(*slot.child, slot.length) : slot.length;
            const bool stops = excess > 0.0F ? allowed > slot.length : excess < 0.0F ? allowed < slot.length : allowed != slot.length;
            if (stops) {
                slot.length = allowed;
                slot.growing = false;
                bounded = true;
            }
        }

        if (!bounded) {
            return;
        }
    }
}

// The free length that growing children leave goes to `justify`, and children start at the nearest whole unit along the main axis, so spaces that do not divide evenly never drift by a unit. A row runs from the right in a right-to-left UI, while start and end across a column follow the direction.
void Linear::place(LayoutContext& layout, const math::Rect2D& line, std::size_t first, std::size_t last, float spacing) {
    Context& context = layout.getContext();
    const std::optional<float> ascent = measureAscent(layout, first, last);
    const auto count = static_cast<float>(last - first);
    float used = spacing * (count - 1.0F);
    for (std::size_t index = first; index < last; ++index) {
        used += slots[index].length;
    }

    const float extra = std::max(0.0F, (horizontal ? line.width : line.height) - used);
    float cursor = horizontal ? line.x : line.y;
    switch (justify) {
    case Justify::Center:
        cursor += extra * 0.5F;
        break;
    case Justify::End:
        cursor += extra;
        break;
    case Justify::SpaceBetween:
        spacing += count > 1.0F ? extra / (count - 1.0F) : 0.0F;
        break;
    case Justify::SpaceAround:
        cursor += extra / count * 0.5F;
        spacing += extra / count;
        break;
    case Justify::SpaceEvenly:
        cursor += extra / (count + 1.0F);
        spacing += extra / (count + 1.0F);
        break;
    case Justify::Start:
        break;
    }

    for (std::size_t index = first; index < last; ++index) {
        Component& child = *slots[index].child;
        const float length = slots[index].length;
        const Alignment alignment = getChildAlignment(child);
        if (horizontal) {
            const float measured = alignment == Alignment::Stretch ? 0.0F : measureGrown(layout, child, length).y;
            const float height = alignment == Alignment::Stretch ? std::min(child.clampHeight(line.height), line.height) : std::min(measured, line.height);
            const float top = alignment == Alignment::Baseline && ascent ? line.y + *ascent - child.getBaseline().value_or(measured) : align(alignment, line.y, line.height, height);
            const math::Rect2D placed = context.mirror({std::round(cursor), top, length, height}, line);
            child.arrange(layout, {std::round(placed.x), std::floor(placed.y), length, height});
        } else {
            const float width = alignment == Alignment::Stretch ? std::min(child.clampWidth(line.width), line.width) : std::min(child.measure(layout, Constraints::forWidth(line.width)).x, line.width);
            child.arrange(layout, {std::floor(context.alignHorizontally(alignment, line.x, line.width, width)), std::round(cursor), width, length});
        }

        cursor += length + spacing;
    }
}

// The room the container has across its lines beyond what they take goes to `alignLines`, which by default shares it among the lines, so the children that stretch fill it. The lines of a column run from the right in a right-to-left UI, and lines that take more room than the container are cut at its edges as it draws.
void Linear::arrangeLines(LayoutContext& layout, const math::Rect2D& inner) {
    Context& context = layout.getContext();
    breakLines(layout, horizontal ? inner.width : inner.height, inner.width);
    lineBreadths.clear();
    const float lineSpacing = getLineGap(context);
    const auto count = static_cast<float>(lineStarts.size());
    float total = lineSpacing * (count - 1.0F);
    for (std::size_t line = 0; line < lineStarts.size(); ++line) {
        lineBreadths.push_back(measureLine(layout, lineStarts[line], getLineEnd(line), inner.width));
        total += lineBreadths.back();
    }

    const float room = horizontal ? inner.height : inner.width;
    const float extra = std::max(0.0F, room - total);
    overflowing = total > room;

    float cursor = horizontal ? inner.y : inner.x;
    float between = lineSpacing;
    float stretch = 0.0F;
    switch (alignLines) {
    case LineAlignment::Center:
        cursor += extra * 0.5F;
        break;
    case LineAlignment::End:
        cursor += extra;
        break;
    case LineAlignment::SpaceBetween:
        between += count > 1.0F ? extra / (count - 1.0F) : 0.0F;
        break;
    case LineAlignment::SpaceAround:
        cursor += extra / count * 0.5F;
        between += extra / count;
        break;
    case LineAlignment::Stretch:
        stretch = extra / count;
        break;
    case LineAlignment::Start:
        break;
    }

    const float spacing = getGap(context);
    for (std::size_t line = 0; line < lineStarts.size(); ++line) {
        const float breadth = lineBreadths[line] + stretch;
        const math::Rect2D bounds = horizontal ? math::Rect2D{inner.x, std::floor(cursor), inner.width, breadth} : context.mirror({std::floor(cursor), inner.y, breadth, inner.height}, inner);
        place(layout, bounds, lineStarts[line], getLineEnd(line), spacing);
        cursor += breadth + between;
    }
}

// A container that clips its children, such as a panel, cuts them at the edges of its box, padding included, so content taller than the container never draws over what lies around it, and a row or a column whose lines overflow it cuts them a little past those edges, so the focus rings of the children still show.
void Linear::render(Context& context, const math::Rect2D&) {
    drawClipped(context, getBounds());
}

void Linear::drawClipped(Context& context, const math::Rect2D& clip) {
    const bool clipped = clipsChildren() || overflowing;
    if (clipsChildren()) {
        context.pushClip(clip);
    } else if (overflowing) {
        const float reach = context.getMetric(Theme::Metric::FocusGap) + context.getMetric(Theme::Metric::FocusWidth);
        context.pushClip(clip.expanded(reach));
    }

    drawChildren(context);

    if (clipped) {
        context.popClip();
    }
}

// Children that grow start from nothing but their margin and share the room the others leave along the main axis, so their content never pushes the container past its bounds, and a scroll that grows scrolls inside that room.
void Linear::arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) {
    const math::Rect2D inner = bounds.inset(getPadding(layout.getContext()));
    overflowing = false;
    if (wrap) {
        if (!getLayoutChildren().empty()) {
            arrangeLines(layout, inner);
        }

        return;
    }

    slots.clear();
    for (Component* child : getLayoutChildren()) {
        const bool growing = child->getCommon().grow > 0.0F;
        const float margin = horizontal ? child->getCommon().margin.getHorizontal() : child->getCommon().margin.getVertical();
        const float length = growing ? margin : measureLength(layout, *child, inner.width);
        slots.push_back({.child = child, .base = length, .length = length, .growing = growing});
    }

    if (slots.empty()) {
        return;
    }

    const float spacing = getGap(layout.getContext());
    grow(0, slots.size(), horizontal ? inner.width : inner.height, spacing);
    place(layout, inner, 0, slots.size(), spacing);
}

} // namespace haylen::ui
