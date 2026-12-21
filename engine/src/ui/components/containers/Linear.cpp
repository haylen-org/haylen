#include "ui/components/containers/Linear.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

#include <imgui.h>

#include "haylen/math/Insets.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"

namespace haylen::ui {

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

float Linear::measureLength(LayoutContext& layout, Component& child, float crossLength) const {
    const math::Vec2 measured = child.measure(layout, Constraints::forWidth(crossLength));
    return horizontal ? measured.x : measured.y;
}

float Linear::boundLength(const Component& child, float length) const noexcept {
    return horizontal ? child.boundWidth(length) : child.boundHeight(length);
}

// A column reports the baseline of its first child, and a row the baseline that its children align by.
math::Vec2 Linear::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const math::Insets insets = getPadding(context);
    const float inner = std::max(0.0F, constraints.getAvailableWidth() - insets.getHorizontal());
    if (horizontal && wrap) {
        const math::Vec2 wrapped = measureWrapped(layout, inner);
        if (!lineStarts.empty()) {
            if (const std::optional<float> ascent = measureAscent(layout, 0, getLineEnd(0))) {
                reportBaseline(insets.top + *ascent);
            }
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
        const math::Vec2 measured = child->measure(layout, Constraints::forWidth(width));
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

// The width of a line is the natural width of its children, where a child that grows counts the width its content takes at the length it grows to.
math::Vec2 Linear::measureWrapped(LayoutContext& layout, float inner) {
    Context& context = layout.getContext();
    breakLines(layout, inner);
    const float spacing = getGap(context);
    float width = 0.0F;
    float height = 0.0F;
    for (std::size_t line = 0; line < lineStarts.size(); ++line) {
        const std::size_t first = lineStarts[line];
        const std::size_t last = getLineEnd(line);
        float used = spacing * static_cast<float>(last - first - 1);
        for (std::size_t index = first; index < last; ++index) {
            const Slot& slot = slots[index];
            used += slot.child->getCommon().grow > 0.0F ? slot.child->measure(layout, Constraints::forWidth(slot.length)).x : slot.length;
        }

        width = std::max(width, used);
        height += measureLine(layout, first, last) + (line > 0 ? getLineGap(context) : 0.0F);
    }

    return {width, height};
}

// Lines take children while they fit, a child that grows at its minimum width and every other child at its natural width, and a child wider than the whole row takes a line of its own. A child also starts a line of its own when joining would leave a child that grows on the line too narrow to show its content whole, such as a title that grows with the text size of the system, unless its own content is wider than the whole row, which no line shows whole. The children that grow then share the room their line leaves.
void Linear::breakLines(LayoutContext& layout, float inner) {
    slots.clear();
    lineStarts.clear();
    const float spacing = getGap(layout.getContext());
    float used = 0.0F;
    for (Component* child : getLayoutChildren()) {
        const bool growing = child->getCommon().grow > 0.0F;
        const float length = growing ? child->boundWidth(child->getCommon().margin.getHorizontal()) : child->measure(layout, Constraints::forWidth(inner)).x;
        const bool fits = !slots.empty() && used + spacing + length <= inner;
        slots.push_back({.child = child, .base = length, .length = length, .growing = growing});

        if (fits && showsContent(layout, lineStarts.back(), slots.size(), inner, spacing)) {
            used += spacing + length;
            continue;
        }

        lineStarts.push_back(slots.size() - 1);
        used = length;
    }

    for (std::size_t line = 0; line < lineStarts.size(); ++line) {
        grow(lineStarts[line], getLineEnd(line), inner, spacing);
    }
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
bool Linear::fitsContent(LayoutContext& layout, Component& child, float width) {
    return child.measure(layout, Constraints::forWidth(width)).x <= width + kFitSlack;
}

float Linear::measureLine(LayoutContext& layout, std::size_t first, std::size_t last) const {
    float height = 0.0F;
    float descent = 0.0F;
    for (std::size_t index = first; index < last; ++index) {
        Component& child = *slots[index].child;
        const float measured = child.measure(layout, Constraints::forWidth(slots[index].length)).y;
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

        const float measured = child.measure(layout, Constraints::forWidth(slots[index].length)).y;
        ascent = std::max(ascent.value_or(0.0F), child.getBaseline().value_or(measured));
    }

    return ascent;
}

std::size_t Linear::getLineEnd(std::size_t line) const noexcept {
    return line + 1 < lineStarts.size() ? lineStarts[line + 1] : slots.size();
}

// Growing children share the free length by their factors from the length they start from, every time from the start, so a line that grows again takes the same lengths, and a child that its minimum or maximum size stops keeps that size and leaves the rest to the others.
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
        bool bounded = false;
        for (std::size_t index = first; index < last; ++index) {
            Slot& slot = slots[index];
            if (!slot.growing) {
                continue;
            }

            slot.length = slot.base + free * slot.child->getCommon().grow / growth;
            const float allowed = boundLength(*slot.child, slot.length);
            if (allowed != slot.length) {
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
            const float measured = alignment == Alignment::Stretch ? 0.0F : child.measure(layout, Constraints::forWidth(length)).y;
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

// Lines share the height the row has beyond what they take, so the children that stretch fill it, and lines taller than the row are cut at its edges as it draws.
void Linear::arrangeLines(LayoutContext& layout, const math::Rect2D& inner) {
    Context& context = layout.getContext();
    breakLines(layout, inner.width);
    lineHeights.clear();
    float total = getLineGap(context) * static_cast<float>(lineStarts.size() - 1);
    for (std::size_t line = 0; line < lineStarts.size(); ++line) {
        lineHeights.push_back(measureLine(layout, lineStarts[line], getLineEnd(line)));
        total += lineHeights.back();
    }

    const float extra = std::max(0.0F, inner.height - total) / static_cast<float>(lineStarts.size());
    overflowing = total > inner.height;

    const float spacing = getGap(context);
    float y = inner.y;
    for (std::size_t line = 0; line < lineStarts.size(); ++line) {
        const float height = lineHeights[line] + extra;
        place(layout, {inner.x, std::floor(y), inner.width, height}, lineStarts[line], getLineEnd(line), spacing);
        y += height + getLineGap(context);
    }
}

// A container that clips its children, such as a panel, cuts them at the edges of its box, padding included, so content taller than the container never draws over what lies around it, and a row whose lines overflow it cuts them a little past those edges, so the focus rings of the children still show.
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
    if (horizontal && wrap) {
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
