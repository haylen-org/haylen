#include "ui/ScrollFocus.hpp"

#include <optional>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

bool ScrollFocus::follow(Context& context, Scroller& scroller, ItemStack::Id area, bool mirrored) {
    const std::optional<int> step = context.getFocus().takeStep(area);
    if (!step) {
        return false;
    }

    scroller.step(mirrored ? -*step : *step);
    return true;
}

void ScrollFocus::add(Context& context, const Scroller& scroller, const Area& area) {
    if (scroller.getMaximum() <= 0.0) {
        return;
    }

    FocusNavigator& focus = context.getFocus();
    if (!focus.hasNavigableSince(area.firstTarget)) {
        const ItemStack::Id stop = context.getId("##reading");
        focus.addTarget(stop, area.view);
        context.getAccessibility().aim(stop);
        Widgets::showFocusRing(context, area.view, stop, context.getMetric(Theme::Metric::ControlRadius));
    }

    // The navigator counts from the left or the top, and from where the motion under way ends, so a held direction never runs past a control.
    const double destination = scroller.getDestination();
    const double rest = scroller.getMaximum() - destination;
    const double moving = destination - scroller.getOffset();
    focus.addScrollArea({
        .id = area.id,
        .view = area.view,
        .firstTarget = area.firstTarget,
        .horizontal = area.horizontal,
        .before = static_cast<float>(area.mirrored ? rest : destination),
        .after = static_cast<float>(area.mirrored ? destination : rest),
        .moving = static_cast<float>(area.mirrored ? -moving : moving),
        .resting = scroller.isResting(),
    });
}

} // namespace haylen::ui
