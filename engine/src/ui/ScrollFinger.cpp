#include "ui/ScrollFinger.hpp"

#include <optional>

#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "ui/ScrollArbiter.hpp"
#include "ui/Scroller.hpp"

namespace haylen::ui {

bool ScrollFinger::follow(Context& context, Scroller& scroller, ItemStack::Id id, const math::Rect2D& bounds, bool horizontal, bool underPointer, bool rightToLeft) {
    mirrored = rightToLeft && horizontal;
    ScrollArbiter& arbiter = context.getBackend().getScrollArbiter();
    const ScrollArbiter::Press& press = arbiter.getPress();
    bool held = false;

    // A finger that lands on content that glides stops it where it is and drags it from there, as the content of a touch screen does.
    if (press.began) {
        pressed = underPointer;
        dragging = false;

        if (pressed && press.touch && scroller.isGliding()) {
            scroller.stop();
            arbiter.catchDrag(id, bounds, horizontal, getRoom(scroller, mirrored, false));
            held = true;
        }
    }

    if (dragging && press.down) {
        const ScrollArbiter::DragShare share = arbiter.takeDragShare(id, getRoom(scroller, mirrored, false));
        scroller.drag(toOffset(share.distance, mirrored), toOffset(getSpeed(press, horizontal), mirrored), share.chained);
        return held;
    }

    // A finger that flicks past the slop and lifts before the area took it takes the area as it lifts, so the content still flings.
    if (!dragging && pressed && press.touch && (press.down || press.lifted)) {
        held = take(context, scroller, id, bounds, horizontal) || held;
    }

    if (!press.down) {
        if (dragging) {
            const ScrollArbiter::Fling release = arbiter.takeRelease(id, scroller.getPhysics());
            scroller.release(toOffset(release.velocity, mirrored), release.late);
        }

        pressed = false;
        dragging = false;
    }

    passFlings(arbiter, scroller, id, mirrored, context.getDeltaSeconds());
    return held;
}

bool ScrollFinger::take(Context& context, Scroller& scroller, ItemStack::Id id, const math::Rect2D& bounds, bool horizontal) {
    ScrollArbiter& arbiter = context.getBackend().getScrollArbiter();
    const ScrollArbiter::DragRoom room = getRoom(scroller, mirrored, false);
    const Component* node = context.getDrawingNode();
    const bool won = node != nullptr && node->getPointerState().hasWonScroll(horizontal);
    if (scroller.getMaximum() <= 0.0 || !arbiter.takeDrag(id, bounds, horizontal, room, won)) {
        return false;
    }

    if (context.getItems().getActive() != 0 && !context.getBackend().isEditingText()) {
        context.getItems().clearActive();
    }

    dragging = true;

    const ScrollArbiter::DragShare share = arbiter.takeDragShare(id, room);
    scroller.grab(toOffset(share.distance, mirrored), toOffset(getSpeed(arbiter.getPress(), horizontal), mirrored), share.chained);
    return true;
}

ScrollArbiter::DragRoom ScrollFinger::getRoom(const Scroller& scroller, bool withFinger, bool pulls, double pulled) noexcept {
    const Scroller::Room room = scroller.getRoom();
    return ScrollArbiter::DragRoom::along(room.start - pulled, scroller.getMaximum(), withFinger, pulls);
}

double ScrollFinger::getSpeed(const ScrollArbiter::Press& press, bool horizontal) noexcept {
    return horizontal ? press.velocity.x : press.velocity.y;
}

double ScrollFinger::toOffset(double fingerMotion, bool withFinger) noexcept {
    return withFinger ? fingerMotion : -fingerMotion;
}

void ScrollFinger::passFlings(ScrollArbiter& arbiter, Scroller& scroller, ItemStack::Id id, bool withFinger, float seconds) {
    if (const std::optional<ScrollArbiter::Fling> fling = arbiter.takeFling(id)) {
        scroller.release(toOffset(fling->velocity, withFinger), fling->late);
    }

    if (const std::optional<Scroller::Handoff> handoff = scroller.findHandoff(seconds)) {
        arbiter.handFling(id, {.velocity = toOffset(handoff->velocity, withFinger), .late = handoff->late});
    }
}

} // namespace haylen::ui
