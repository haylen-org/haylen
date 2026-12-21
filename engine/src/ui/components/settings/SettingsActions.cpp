#include "ui/components/settings/SettingsActions.hpp"

#include <algorithm>
#include <cmath>
#include <ranges>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"

namespace haylen::ui {

// The buttons take the width of one row while they fit in it, and otherwise the width they stack across.
math::Vec2 SettingsActions::measureContent(LayoutContext& layout, const Constraints& constraints) {
    const float availableWidth = constraints.getAvailableWidth();
    const float spacing = layout.getContext().getMetric(Theme::Metric::ItemSpacing);
    if (isStacked(layout, availableWidth)) {
        float height = 0.0F;
        for (Component* child : getLayoutChildren()) {
            height += child->measure(layout, Constraints::forWidth(availableWidth)).y + spacing;
        }

        return {availableWidth, height};
    }

    math::Vec2 size;
    for (Component* child : getLayoutChildren()) {
        const math::Vec2 measured = child->measure(layout, Constraints::unbounded());
        size = {size.x + measured.x + spacing, std::max(size.y, measured.y)};
    }

    return {std::max(0.0F, size.x - spacing), size.y + spacing};
}

// The buttons stand below the spacing that parts them from the rows. In one row they line up to the end edge, which is the left one in a right-to-left UI, and center across the height of the tallest, so a link stands on the middle line of the buttons beside it. When they do not fit in one row they stack across the width, with the last one, usually the main action, on top.
void SettingsActions::arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) {
    Context& context = layout.getContext();
    const float spacing = context.getMetric(Theme::Metric::ItemSpacing);
    const float top = bounds.y + spacing;
    if (isStacked(layout, bounds.width)) {
        float y = top;
        for (Component* child : getLayoutChildren() | std::views::reverse) {
            const float height = child->measure(layout, Constraints::forWidth(bounds.width)).y;
            child->arrange(layout, {bounds.x, y, bounds.width, height});
            y += height + spacing;
        }

        return;
    }

    const float height = std::max(0.0F, bounds.height - spacing);
    float x = bounds.getRight();
    for (Component* child : getLayoutChildren() | std::views::reverse) {
        const math::Vec2 size = child->measure(layout, Constraints::unbounded());
        x -= size.x;
        child->arrange(layout, context.mirror({x, std::floor(top + (height - size.y) * 0.5F), size.x, size.y}, bounds));
        x -= spacing;
    }
}

// The buttons draw from the last one, the main action, so the focus and screen readers reach it first.
void SettingsActions::render(Context& context, const math::Rect2D&) {
    for (Component* child : getLayoutChildren() | std::views::reverse) {
        child->draw(context);
    }
}

bool SettingsActions::isStacked(LayoutContext& layout, float width) {
    const float spacing = layout.getContext().getMetric(Theme::Metric::ItemSpacing);
    float row = 0.0F;
    for (Component* child : getLayoutChildren()) {
        row += child->measure(layout, Constraints::unbounded()).x + (row > 0.0F ? spacing : 0.0F);
    }

    return row > width;
}

} // namespace haylen::ui
