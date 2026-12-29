#include "ui/EdgeBackView.hpp"

#include <algorithm>
#include <utility>

#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/NavigationStack.hpp"
#include "haylen/ui/input/GestureArena.hpp"
#include "haylen/ui/input/PointerRegion.hpp"
#include "haylen/ui/layers/GuiLayer.hpp"
#include "ui/ScrollArbiter.hpp"

namespace haylen::ui {

EdgeBackView::EdgeBackView(Backend& drawing, Context& drawingContext, GuiLayer& pointerLayer, const Navigation& owner) : backend(drawing), context(drawingContext), layer(pointerLayer), navigation(owner) {}

// A stack that plays another change or has nothing to go back to shows no edge, which lets go of the finger.
void EdgeBackView::show(NavigationStack& stack, const math::Rect2D& area) {
    const bool dragged = stack.change && stack.change->dragged;
    const bool rests = !stack.change && stack.canGoBack();
    if (!navigation.hasEdgeBack(stack) || (!dragged && !rests)) {
        return;
    }

    const bool mirrored = context.isRightToLeft();
    const math::Rect2D safe = backend.getSafeRect();
    const float inset = std::max(0.0F, mirrored ? area.getRight() - safe.getRight() : safe.x - area.x);
    const float width = std::min(area.width, inset + kWidth / backend.getPointsPerUnit());
    const math::Rect2D band = context.mirror({area.x, area.y, width, area.height}, area);
    const float side = mirrored ? -1.0F : 1.0F;
    const bool chosen = stack.getEdgeBack().value_or(navigation.getEdgeBack().value_or(false));
    stack.edgeRegion->setInterest({.pansHorizontally = true, .panSide = mirrored ? -1 : 1});
    layer.showEdge(stack.edgeRegion, band, context.getPointerPane(), chosen);
    follow(stack, std::max(1.0F, area.width), side);
    stack.edgeRegion->getState().settle();
}

// The press of the edge starts where the travel of the finger became a drag, so the screens never jump by the slop.
void EdgeBackView::follow(NavigationStack& stack, float width, float side) {
    const std::optional<PointerState::Press>& press = stack.edgeRegion->getState().getPress();
    const bool won = press && press->won == GestureArena::Gesture::PanHorizontal;
    const bool dragged = stack.change && stack.change->dragged;
    if (won && press->isHeld()) {
        backend.getScrollArbiter().withholdPress();
        const float travel = (press->position.x - press->start.x) * side;
        if (!std::exchange(stack.edgeAsked, true)) {
            request = Request{.stack = stack.weak_from_this(), .kind = Request::Kind::Begin};
        } else if (dragged) {
            request = Request{.stack = stack.weak_from_this(), .kind = Request::Kind::Drag, .value = travel / width};
        }

        return;
    }

    const bool lifted = won && !press->cancelled && !press->down;
    const float speed = backend.getPointer().getVelocity().x * side / width;
    const bool asked = std::exchange(stack.edgeAsked, false);
    if (dragged) {
        request = Request{.stack = stack.weak_from_this(), .kind = lifted ? Request::Kind::Release : Request::Kind::Return, .value = speed};
    } else if (lifted && !asked) {
        request = Request{.stack = stack.weak_from_this(), .kind = Request::Kind::Flick, .value = speed};
    }
}

void EdgeBackView::update() {
    const std::optional<Request> taken = std::exchange(request, std::nullopt);
    const std::shared_ptr<NavigationStack> stack = taken ? taken->stack.lock() : nullptr;
    if (!stack) {
        return;
    }

    switch (taken->kind) {
    case Request::Kind::Begin:
        static_cast<void>(stack->beginBack());
        break;
    case Request::Kind::Drag:
        stack->dragBack(taken->value);
        break;
    case Request::Kind::Release:
        stack->releaseBack(taken->value);
        break;
    case Request::Kind::Flick:
        if (stack->beginBack()) {
            stack->releaseBack(taken->value);
        }

        break;
    case Request::Kind::Return:
        stack->settle();
        break;
    }
}

} // namespace haylen::ui
