#include "ui/components/settings/SettingsForm.hpp"

#include <algorithm>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "ui/components/text/SectionTitle.hpp"

namespace haylen::ui {

// The form reports the baseline of its first child, as a column does.
math::Vec2 SettingsForm::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const float availableWidth = constraints.getAvailableWidth();
    math::Vec2 size;
    bool first = true;
    for (Component* child : getLayoutChildren()) {
        const math::Vec2 measured = child->measure(layout, Constraints::forWidth(availableWidth));
        if (first && child->getBaseline()) {
            reportBaseline(*child->getBaseline());
        }

        size = {std::max(size.x, measured.x), size.y + measured.y + getSpacingBefore(context, *child, first)};
        first = false;
    }

    return size;
}

void SettingsForm::arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) {
    Context& context = layout.getContext();
    float y = bounds.y;
    bool first = true;
    for (Component* child : getLayoutChildren()) {
        y += getSpacingBefore(context, *child, first);
        first = false;
        const math::Vec2 size = child->measure(layout, Constraints::forWidth(bounds.width));
        child->arrange(layout, {bounds.x, y, bounds.width, size.y});
        y += size.y;
    }
}

void SettingsForm::render(Context& context, const math::Rect2D&) {
    drawChildren(context);
}

float SettingsForm::getSpacingBefore(Context& context, const Component& child, bool first) {
    if (first) {
        return 0.0F;
    }

    const float spacing = context.getMetric(Theme::Metric::ItemSpacing);
    return dynamic_cast<const SectionTitle*>(&child) != nullptr ? spacing * 2.0F : spacing * 0.5F;
}

} // namespace haylen::ui
