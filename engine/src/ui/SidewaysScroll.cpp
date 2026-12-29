#include "ui/SidewaysScroll.hpp"

#include <algorithm>

#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "ui/ScrollFade.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

// A mirrored area starts at its right end, so its offset counts from there while the wheel counts from the left.
void SidewaysScroll::follow(Context& context, ItemStack::Id id, const math::Rect2D& area, std::optional<ScrollPhysics> physics, bool withFinger) {
    const ScrollPhysics touch = context.getScrollPhysics(physics, true);
    motion.setPhysics(touch, context.getScrollPhysics(physics, false), false, touch != ScrollPhysics::Stretch);
    motion.setScreen(context.getBackend().getPointsPerUnit(), context.getBackend().getFlingLimits());

    const Component* node = context.getDrawingNode();
    const bool underPointer = node != nullptr && node->getPointerState().isOver();
    mirrored = context.isRightToLeft();
    const double position = mirrored ? motion.getMaximum() - motion.getOffset() : motion.getOffset();
    const Context::WheelScroll wheel = context.takeWheel(id, area, true, position, motion.getMaximum(), underPointer);
    motion.follow(wheel, mirrored ? 1.0 : -1.0);
    if (withFinger) {
        finger.follow(context, motion, id, area, true, underPointer, mirrored);
    }

    motion.update(context.getDeltaSeconds());
    if (motion.isMoving()) {
        context.requestFrame();
    }
}

void SidewaysScroll::moveTo(Context& context, double offset) {
    const double target = std::clamp(offset, 0.0, motion.getMaximum());
    if (context.getConditions().has(StyleKey::Condition::ReducedMotion)) {
        motion.jumpTo(target);
    } else {
        motion.animateTo(target);
    }

    context.requestFrame();
}

bool SidewaysScroll::canMove(FocusDirection direction) const noexcept {
    if (direction != FocusDirection::Left && direction != FocusDirection::Right) {
        return false;
    }

    return isForward(direction) ? motion.getDestination() < motion.getMaximum() : motion.getDestination() > 0.0;
}

void SidewaysScroll::step(Context& context, FocusDirection direction) {
    moveTo(context, motion.getDestination() + static_cast<double>(Widgets::getStep(context, direction)) * context.getMetric(Theme::Metric::ScrollLine));
}

void SidewaysScroll::reveal(Context& context, double start, double length, double view, bool gliding) {
    const double shift = Scroller::getNearestShift(start - motion.getOffset(), length, view);
    if (shift != 0.0 && gliding) {
        moveTo(context, motion.getOffset() + shift);
    } else if (shift != 0.0) {
        motion.jumpTo(motion.getOffset() + shift);
    }
}

std::optional<graphics2d::Renderer2D::Fade> SidewaysScroll::getFade(Context& context, const math::Rect2D& box, bool startCovered) const {
    const double before = startCovered ? 0.0 : motion.getOffset();
    const double after = motion.getMaximum() - motion.getOffset();
    return ScrollFade::getEdges(context, box, true, mirrored ? after : before, mirrored ? before : after);
}

} // namespace haylen::ui
