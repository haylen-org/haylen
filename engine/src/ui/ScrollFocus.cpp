#include "ui/ScrollFocus.hpp"

#include <optional>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

bool ScrollFocus::follow(Context& context, Scroller& scroller, ItemStack::Id area, bool mirrored) {
    // A page of a screen reader goes toward the start or the end of the content, whichever side the area starts at.
    if (const std::optional<int> page = context.getAccessibility().takeScroll(area)) {
        scroller.turnPage(*page);
        return true;
    }

    const std::optional<int> step = context.getFocus().takeStep(area);
    if (!step) {
        return false;
    }

    scroller.step(mirrored ? -*step : *step);
    return true;
}

bool ScrollFocus::reveal(Context& context, Scroller& scroller, const Area& area) {
    AccessibilityTree& accessibility = context.getAccessibility();
    const std::optional<double> shift = accessibility.takeReveal(area.view, area.horizontal);
    if (!shift || *shift == 0.0) {
        return false;
    }

    // The offset of a mirrored area counts from its right end, so its content moves the other way.
    const double before = scroller.getOffset();
    const double direction = area.mirrored ? -1.0 : 1.0;
    scroller.jumpTo(before + *shift * direction);

    const auto moved = static_cast<float>((scroller.getOffset() - before) * direction);
    accessibility.followReveal(area.horizontal ? math::Vec2{-moved, 0.0F} : math::Vec2{0.0F, -moved});
    context.requestFrame();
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

    // A screen reader pages from where the content shows, and an area at an end offers no page past it.
    context.getAccessibility().offerScroll(area.id, area.horizontal, area.mirrored, scroller.getDestination(), scroller.getMaximum(), area.horizontal ? area.view.width : area.view.height);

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
