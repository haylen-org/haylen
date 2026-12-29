#include "ui/ClampedScroll.hpp"

#include <algorithm>

#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/ItemStack.hpp"

namespace haylen::ui {

double ClampedScroll::update(Context& context, ItemStack::Id id, const math::Rect2D& bounds, double maximum, double view, bool hovered, std::optional<ScrollPhysics> physics, bool horizontal) {
    const float seconds = context.getDeltaSeconds();
    motion.setPhysics(context.getScrollPhysics(physics, true), context.getScrollPhysics(physics, false), false, false);
    motion.setScreen(context.getBackend().getPointsPerUnit(), context.getBackend().getFlingLimits());
    motion.setRange(maximum, view);

    // The steps of a wheel glide, while a trackpad moves the content at once and its momentum goes on after its fingers left, since the area has no fling of its own for them.
    if (maximum > 0.0) {
        const Context::WheelScroll wheel = context.takeWheel(id, bounds, horizontal, motion.getOffset(), maximum, hovered);
        const double moved = static_cast<double>(wheel.distance + wheel.momentum);
        if (wheel.motion == Context::WheelScroll::Motion::Glide) {
            motion.follow(wheel, -1.0);
        } else if (moved != 0.0) {
            motion.jumpTo(motion.getOffset() - moved);
        }
    }

    static_cast<void>(ScrollFocus::follow(context, motion, id, false));
    static_cast<void>(finger.follow(context, motion, id, bounds, horizontal, hovered));
    motion.update(seconds);
    if (motion.isMoving()) {
        context.requestFrame();
    }

    return std::clamp(motion.getOffset(), 0.0, maximum);
}

} // namespace haylen::ui
