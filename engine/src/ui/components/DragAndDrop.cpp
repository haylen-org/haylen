#include "ui/components/DragAndDrop.hpp"

#include <algorithm>
#include <optional>

#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/DragSession.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/Painter.hpp"

namespace haylen::ui {

DragAndDrop::Result DragAndDrop::handle(Context& context, const Component& component, std::string_view entry, std::string_view image, ItemStack::Id part, const math::Rect2D& bounds, bool carries) {
    Result result;
    const ItemStack::Id item = part;
    const Component::CommonProperties& common = component.getCommon();
    DragSession& drag = context.getDrag();
    const DragSession::PayloadView payload{.type = common.dragType, .source = component.getId(), .item = entry, .image = image};

    // A drag carries the node and the entry it left while the press of the entry holds it, and shows its picture where the pointer takes it. A finger picks the entry up only after it held it for a long press, since a finger that moves at once scrolls the area around it.
    const std::optional<PointerState::Press>& press = component.getPointerState().getPress();
    const bool dragging = common.draggable && press && press->part == part && press->won == GestureArena::Gesture::DragSource && !press->cancelled;
    if (dragging && press->down) {
        drag.hold(payload, context.getBackend(), press->start, press->position);
        context.carryItem();
        drawPicture(context, image, bounds, press->start, press->position);
        result.dragged = true;
    } else if (dragging) {
        drag.release(press->position);
    }

    // Accept picks the focused entry up, and accept on another entry that accepts its type drops it there. Accept on the carried entry puts it back, and a target that does not accept the type keeps it carried.
    const bool activated = carries && context.getFocus().isActivated(item) && !drag.isDragged();
    const bool carried = drag.isCarried();
    if (activated && carried && drag.isFrom(component.getId(), entry)) {
        drag.cancel();
        return result;
    }

    const Result received = receive(context, component, item, bounds);
    result.hovering = received.hovering;
    result.dropped = received.dropped;
    if (activated && !carried && common.draggable) {
        drag.carry(payload);
        result.picked = true;
    }

    return result;
}

DragAndDrop::Result DragAndDrop::receive(Context& context, const Component& component, ItemStack::Id part, const math::Rect2D& bounds) {
    Result result;
    DragSession& drag = context.getDrag();
    if (!drag.isAcceptedBy(component.getCommon().accepts)) {
        return result;
    }

    // The pointer drops what it drags where it lets go, and accept drops what the focus carries on the part that has the focus.
    const FocusNavigator& focus = context.getFocus();
    const bool pointed = drag.isDragged() && component.getPointerState().isOver() && bounds.contains(drag.getPosition());
    const bool focused = drag.isCarried() && part != 0 && focus.getFocusedTarget() == part;
    result.hovering = pointed || focused;

    if ((pointed && drag.isDropping()) || (focused && focus.isActivated(part))) {
        result.dropped = std::pair{drag.getPayload().source, drag.getPayload().item};
        drag.takeDrop();
    }

    return result;
}

void DragAndDrop::drawMark(Context& context, const math::Rect2D& bounds, float radius) {
    DrawList& list = context.getFrameDrawList();
    Painter painter(list);
    Surfaces::outline(painter, bounds, context.getColor(Theme::Color::Accent), radius, context.getMetric(Theme::Metric::FocusWidth));
    context.play(list);
}

// The picture draws in the drag layer above every GUI, centered where the entry would be if it followed the pointer from where the press took it, but never so far that the pointer leaves it, on a panel that lets what lies under it show through.
void DragAndDrop::drawPicture(Context& context, std::string_view image, const math::Rect2D& bounds, math::Vec2 start, math::Vec2 position) {
    const float side = std::min(bounds.width, bounds.height);
    const float half = side * 0.5F;
    const math::Vec2 grab = bounds.getCenter() - start;
    const math::Vec2 center = position + math::Vec2{std::clamp(grab.x, -half, half), std::clamp(grab.y, -half, half)};
    const math::Rect2D picture{center.x - half, center.y - half, side, side};
    const math::Color panel = context.getColor(Theme::Color::Raised);
    const float radius = context.getMetric(Theme::Metric::PanelRadius);

    context.beginDragLayer();
    DrawList& list = context.getFrameDrawList();
    Painter painter(list);
    painter.drawShape({
        .bounds = picture,
        .radii = {radius, radius, radius, radius},
        .color = panel.withAlpha(panel.a * kPictureBackgroundAlpha),
        .borderWidth = context.getMetric(Theme::Metric::BorderWidth),
        .borderColor = context.getColor(Theme::Color::Border),
    });

    if (!image.empty()) {
        painter.drawImage(context.getImage(image, {side, side}), picture);
    }

    context.play(list);
    context.endDragLayer();
}

void DragAndDrop::drawCarried(Context& context, ItemStack::Id item, const math::Rect2D& bounds) {
    const DragSession& drag = context.getDrag();
    if (!drag.isCarried() || drag.getPayload().image.empty() || context.getFocus().getFocusedTarget() != item) {
        return;
    }

    const float side = std::min(bounds.width, bounds.height) * 0.6F;
    DrawList& list = context.getFrameDrawList();
    Painter painter(list);
    painter.drawImage(context.getImage(drag.getPayload().image, {side, side}), {bounds.getRight() - side * 0.75F, bounds.y - side * 0.25F, side, side}, math::Color::white().withAlpha(0.85F));
    context.play(list);
}

} // namespace haylen::ui
