#include "ui/components/inputs/PlayArea.hpp"

#include <algorithm>
#include <optional>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void PlayArea::describe(KindBuilder<PlayArea>& builder) {
    const core::TypeDescriptor::Flags animated{.animate = true, .inspect = true};
    builder.name("PlayArea");
    builder.property<&PlayArea::radius>("radius", {.invalidation = Invalidation::kPaint, .minimum = 0.0, .maximum = kMaxRadius, .flags = animated});
    builder.property<&PlayArea::cornerColor>("cornerColor", {.invalidation = Invalidation::kPaint, .flags = {.inspect = true}});
}

// A press that goes down on the area takes the focus, while a press on a control drawn over the game, such as a touch control, goes to that control. The game takes the whole box of the area, padding included.
GestureInterest PlayArea::getGestureInterest(const PointerEvent&) const {
    return {.tap = true, .appPress = true};
}

void PlayArea::render(Context& context, const math::Rect2D&) {
    const math::Rect2D& bounds = getBounds();
    const ItemStack::Id itemId = context.getId("##play");
    context.getFocus().addPlayArea(itemId, bounds);

    const std::optional<PointerState::Press>& press = getPointerState().getPress();
    if (takeFocusRequest() || (press && press->began)) {
        Widgets::focusItem(context, itemId, bounds);
    }

    Widgets::showFocusRing(context, bounds, itemId, radius);
}

// A border as wide as the radius runs around the area with its inner edge on the rounded corners of the area. It draws clipped to the four bands along the edges of the area, since it covers nothing in the middle, where a border as large as the game would cost the GPU as much as a picture over the game.
void PlayArea::paint(PaintContext& paintContext, Painter& painter) {
    if (radius <= 0.0F) {
        return;
    }

    const math::Rect2D& area = paintContext.getBounds();
    const float corner = std::min(radius, std::min(area.width, area.height) * 0.5F);
    const float reach = corner * 2.0F;
    const math::Color color = cornerColor.value_or(paintContext.getContext().getColor(Theme::Color::Background));
    const graphics2d::Shape2D frame{.bounds = area.inset(math::Insets::uniform(-corner)), .radii = {reach, reach, reach, reach}, .color = math::Color::transparent(), .borderWidth = corner, .borderColor = color};
    const math::Rect2D sides = area.inset(math::Insets{0.0F, corner, 0.0F, corner});
    for (const math::Rect2D& band : {math::Rect2D{area.x, area.y, area.width, corner}, math::Rect2D{area.x, sides.getBottom(), area.width, corner}, math::Rect2D{area.x, sides.y, corner, sides.height}, math::Rect2D{area.getRight() - corner, sides.y, corner, sides.height}}) {
        painter.pushClip(band);
        painter.drawShape(frame);
        painter.popClip();
    }
}

bool PlayArea::describeAccessibility(Context&, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::PlayArea;
    element.actions = platform::AccessibilityElement::Activate;
    return true;
}

} // namespace haylen::ui
