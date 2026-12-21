#include "ui/components/containers/Scroll.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/JsonValidator.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/ScrollFade.hpp"
#include "ui/ScrollStretch.hpp"

namespace haylen::ui {

void Scroll::describe(KindBuilder<Scroll>& builder) {
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    builder.name("Scroll").parts({"scrollbar"});
    builder.property<&Scroll::scrollbarShown>("scrollbar", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.custom<&Scroll::readAxis, &Scroll::writeAxis>("axis", {.invalidation = Invalidation::kLayout});
    builder.property<&Scroll::snap>("snap", {.flags = inspected});
    builder.choice<&Scroll::physics>("scrollPhysics", {.flags = inspected});
    builder.property<&Scroll::penScrolls>("penScrolls", {.flags = inspected});
    builder.property<&Scroll::fill>("fill", {.invalidation = Invalidation::kLayout, .flags = inspected});
}

void Scroll::readAxis(PropertyReader& reader, std::string_view name, Invalidation what) {
    std::string axis = horizontal ? "horizontal" : "vertical";
    reader.read(name, what, axis);
    if (axis != "vertical" && axis != "horizontal") {
        reader.fail(name, "must be \"vertical\" or \"horizontal\"");
    }

    horizontal = axis == "horizontal";
}

core::Json Scroll::writeAxis(std::string_view) const {
    return horizontal ? "horizontal" : "vertical";
}

bool Scroll::describeAccessibility(Context&, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::ScrollArea;
    return true;
}

void Scroll::command(Context& context, std::string_view name, const core::Json& arguments) {
    if (name != "scrollTo") {
        Component::command(context, name, arguments);
        return;
    }

    Request next = readRequest(arguments);
    if (next.offset) {
        request = std::move(next);
        return;
    }

    if (next.node.empty() || findNode(*this, next.node) == nullptr) {
        throw std::invalid_argument("The scroll \"" + getId() + "\" holds no node with the id \"" + next.node + "\".");
    }

    request = std::move(next);
    context.revealNode(arguments);
}

Scroll::Request Scroll::readRequest(const core::Json& arguments) const {
    if (!arguments.is_object() || arguments.contains("node") == arguments.contains("offset")) {
        throw std::invalid_argument("The \"scrollTo\" command of a \"scroll\" takes a table with either \"node\" or \"offset\".");
    }

    core::JsonValidator::requireKnownKeys(arguments, {"node", "offset", "align", "animated"}, "the \"scrollTo\" command of a \"scroll\"");
    std::vector<std::string_view> used;
    PropertyReader reader(arguments, getKind(), used);
    Request next;
    float offset = 0.0F;
    reader.read("node", Invalidation::kNone, next.node);
    reader.read("offset", Invalidation::kLayout, offset, 0.0F, 1e9F);
    reader.readChoice<Align>("align", Invalidation::kLayout, next.align);
    reader.read("animated", Invalidation::kNone, next.animated);
    reader.finish();

    if (arguments.contains("offset")) {
        next.offset = offset;
    }

    return next;
}

// A node that a scroll inside this one brings into view comes into view here too, so it shows on the screen and not only in the inner scroll.
void Scroll::followReveal(const Context& context) {
    const core::Json* revealed = context.getRevealedNode();
    if (revealed == nullptr) {
        return;
    }

    Request next = readRequest(*revealed);
    if (findNode(*this, next.node) == nullptr || (request && request->node == next.node)) {
        return;
    }

    request = std::move(next);
}

const Component* Scroll::findNode(const Component& parent, std::string_view id) {
    for (const auto& child : parent.getChildren()) {
        if (child->getId() == id) {
            return child.get();
        }

        if (const Component* found = findNode(*child, id)) {
            return found;
        }
    }

    return nullptr;
}

// A horizontal scroll adds the lane of its bar to its height while its child is wider than it, so the child keeps the height it measures.
math::Vec2 Scroll::measureContent(LayoutContext& layout, const Constraints& constraints) {
    auto visible = getLayoutChildren();
    if (visible.empty()) {
        return {};
    }

    const float availableWidth = constraints.getAvailableWidth();
    const math::Vec2 size = visible.front()->measure(layout, Constraints::forWidth(horizontal ? Constraints::kUnbounded : availableWidth));
    const float lane = horizontal && scrollbarShown && size.x > availableWidth ? Scrollbar::getLane(layout.getContext(), true) : 0.0F;
    return {std::min(size.x, availableWidth), size.y + lane};
}

// The bar takes its lane while the child at the whole width is longer than the area, so the content never moves back and forth as the bar comes and goes. The child lies in the box the lane leaves at the start of its content, and the scroll moves it by its offset only as it draws.
void Scroll::arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) {
    Context& context = layout.getContext();
    auto visible = getLayoutChildren();
    Component* child = visible.empty() ? nullptr : visible.front();
    math::Vec2 size = child != nullptr ? child->measure(layout, Constraints::forWidth(horizontal ? Constraints::kUnbounded : bounds.width)) : math::Vec2{};
    overflowing = scrollbarShown && (horizontal ? size.x > bounds.width : size.y > bounds.height);
    contentBox = overflowing ? Scrollbar::getContentBox(context, bounds, bounds, horizontal) : bounds;
    if (child == nullptr) {
        return;
    }

    if (overflowing && !horizontal) {
        size = child->measure(layout, Constraints::forWidth(contentBox.width));
    }

    child->arrange(layout, place(context, *child, size, contentBox));
}

GestureInterest Scroll::getGestureInterest(const PointerEvent&) const {
    const bool scrolls = scroller.getMaximum() > 0.0;
    return {.scrollsHorizontally = horizontal && scrolls, .scrollsVertically = !horizontal && scrolls, .gliding = scroller.isGliding(), .penScrolls = penScrolls};
}

// The scroll is an area of the display list of its GUI: its content draws inside its clip, moved by its offset, and the focus that lands on a control inside it brings the control into view as the content drew.
void Scroll::render(Context& context, const math::Rect2D& bounds) {
    if (bounds.isEmpty()) {
        return;
    }

    auto visible = getLayoutChildren();
    Component* child = visible.empty() ? nullptr : visible.front();
    const math::Rect2D box = contentBox.translated(getBounds().getMin() - getLayoutBounds().getMin());
    const math::Rect2D arranged = child != nullptr ? child->getArrangedRect() : math::Rect2D{};
    const float view = horizontal ? box.width : box.height;
    const ItemStack::Id area = context.getId("##scroll");

    // The part of the area that the on-screen keyboard covers joins the end of the content, so what lies under the keyboard scrolls above it.
    const float cover = horizontal ? 0.0F : context.getBackend().getKeyboardCover(box);
    scroller.setPhysics(context.getScrollPhysics(physics, true), context.getScrollPhysics(physics, false), snap, true);
    scroller.setRange(std::max(0.0F, (horizontal ? arranged.width : arranged.height + cover) - view), view);
    if (restoredOffset) {
        scroller.jumpTo(*std::exchange(restoredOffset, std::nullopt));
    }

    followReveal(context);

    // The wheel, the finger and an item dragged near an end move the content along the axis, and the bar takes the pointer in its lane before the content does.
    const bool underPointer = getPointerState().isOver();
    const Context::WheelScroll wheel = context.takeWheel(area, bounds, horizontal, scroller.getOffset(), scroller.getMaximum(), underPointer);
    const bool wheeled = wheel.motion != Context::WheelScroll::Motion::None;
    scroller.follow(wheel, -1.0, context.getDeltaSeconds());

    if (wheeled) {
        request.reset();
    }

    if (const float edge = context.takeEdgeScroll(area, bounds, horizontal, scroller.getOffset(), scroller.getMaximum()); edge != 0.0F) {
        scroller.jumpTo(scroller.getOffset() + static_cast<double>(edge));
        request.reset();
    }

    if (finger.follow(context, scroller, area, bounds, horizontal, underPointer)) {
        request.reset();
    }

    if (overflowing) {
        if (const std::optional<double> offset = scrollbar.interact(context, bounds, horizontal, false, scroller.getOffset(), scroller.getMaximum(), view)) {
            scroller.jumpTo(*offset);
            request.reset();
        }
    }

    const bool touched = (underPointer && (wheeled || context.getBackend().getPointer().isDown())) || context.getItems().getActive() != 0;
    idle = touched ? 0.0F : idle + context.getDeltaSeconds();
    scroller.update(context.getDeltaSeconds());

    // The content draws moved back by the offset on the pixels of the screen, so it moves smoothly and goes past an end or stretches there.
    const double offset = ScrollStretch::getShownOffset(scroller);
    const LayoutContext layout(context);
    const float applied = horizontal ? layout.roundX(static_cast<float>(offset)) : layout.roundY(static_cast<float>(offset));
    const math::Vec2 translation = horizontal ? math::Vec2{-applied, 0.0F} : math::Vec2{0.0F, -applied};
    const math::Vec2 origin = box.getMin() + translation;

    // The child draws only inside the box the lane leaves, faded along the edges it continues past.
    FocusNavigator& focus = context.getFocus();
    const std::size_t firstTarget = focus.getTargetCount();
    points.clear();
    if (child != nullptr) {
        const double shownOffset = std::clamp(offset, 0.0, scroller.getMaximum());
        context.pushClip(box);
        context.getAccessibility().clipChildren(context, -translation);
        const bool faded = ScrollFade::begin(context, box, horizontal, shownOffset, scroller.getMaximum() - shownOffset);
        const bool stretched = ScrollStretch::begin(context, scroller, box, horizontal, false);
        context.pushTranslation(translation);
        child->draw(context);
        context.popTranslation();

        if (stretched) {
            ScrollStretch::end(context);
        }

        if (faded) {
            ScrollFade::end(context);
        }

        context.popClip();

        // The items of the child are the places snapping settles on, measured from the start of the content where the layout placed them.
        for (const auto& item : child->getChildren()) {
            const math::Rect2D& placed = item->getLayoutBounds();
            if (item->getCommon().visible && !placed.isEmpty()) {
                points.push_back(horizontal ? placed.x - contentBox.x : placed.y - contentBox.y);
            }
        }
    }

    if (const std::optional<double> revealed = focus.revealIn(firstTarget, box, horizontal, scroller.getOffset(), scroller.getMaximum())) {
        scroller.jumpTo(*revealed);
        request.reset();
    }

    // A scroll without motion jumps to its node until the node stays where it shows, since a scroll inside this one moves the node in the same frame.
    if (request) {
        const std::optional<double> target = findTarget(*request, origin, view);
        const bool reached = target && std::fabs(*target - scroller.getOffset()) <= kSettleDistance;
        if (!target) {
            request.reset();
        } else if (!request->animated && reached) {
            request.reset();
        } else if (!request->animated) {
            scroller.jumpTo(*target);
        } else if (scroller.isResting() && reached) {
            request.reset();
        } else {
            scroller.animateTo(*target);
        }

        idle = 0.0F;
    }

    settle();

    // The content that moves, a scroll that a request still aims and a snap that waits for the content to rest keep the frames coming.
    if (scroller.isMoving() || request || (snap && idle < kSnapDelay)) {
        context.requestFrame();
    }

    const Scrollbar::Look look = overflowing ? scrollbar.getLook(getBounds().getMin() - getLayoutBounds().getMin(), 1.0F) : Scrollbar::Look{.alpha = 0.0F};
    if (look != barLook) {
        barLook = look;
        invalidateHighlight();
    }
}

void Scroll::paint(PaintContext&, Painter& painter) {
    painter.drawChildren();
    painter.drawLayer(PaintLayer::Highlight);
}

void Scroll::paintHighlight(PaintContext& paintContext, Painter& painter) {
    Scrollbar::paintLook(painter, paintContext.getContext(), barLook);
}

// The child spans the scrolling axis at its measured length, or at least the length of the area when the scroll fills, and stretches across the other axis within its size bounds, or sits there at the alignment it sets.
math::Rect2D Scroll::place(Context& context, Component& child, math::Vec2 size, const math::Rect2D& view) const {
    const Alignment alignment = child.getCommon().align.value_or(Alignment::Stretch);
    if (horizontal) {
        const float height = alignment == Alignment::Stretch ? std::min(child.clampHeight(view.height), view.height) : std::min(size.y, view.height);
        return {view.x, std::floor(align(alignment, view.y, view.height, height)), fill ? std::max(size.x, view.width) : size.x, height};
    }

    const float width = alignment == Alignment::Stretch ? std::min(child.clampWidth(view.width), view.width) : std::min(size.x, view.width);
    return {std::floor(context.alignHorizontally(alignment, view.x, view.width, width)), view.y, width, fill ? std::max(size.y, view.height) : size.y};
}

// A node scrolls only as far as it needs to show whole with `nearest`, and aligns its start, middle or end with the view otherwise. The node counts where it drew in this frame from where the start of the content drew, so a node that a scroll inside this one moved comes into view where the person sees it.
std::optional<double> Scroll::findTarget(const Request& value, math::Vec2 origin, double view) const {
    if (value.offset) {
        return std::clamp(static_cast<double>(*value.offset), 0.0, scroller.getMaximum());
    }

    const Component* node = findNode(*this, value.node);
    if (node == nullptr || !node->getCommon().visible) {
        return std::nullopt;
    }

    const math::Rect2D area = node->getBounds();
    const double position = horizontal ? area.x - origin.x : area.y - origin.y;
    const double length = horizontal ? area.width : area.height;
    const double current = scroller.getOffset();
    double target = current;
    switch (value.align) {
    case Align::Start:
        target = position;
        break;
    case Align::Center:
        target = position + (length - view) * 0.5;
        break;
    case Align::End:
        target = position + length - view;
        break;
    case Align::Nearest:
        target = current + Scroller::getNearestShift(position - current, length, view);
        break;
    }

    return std::clamp(target, 0.0, scroller.getMaximum());
}

// Once the player lets go and the content rests, it glides to the item of the child nearest to where it stopped.
void Scroll::settle() {
    if (!snap || points.empty() || finger.isDragging() || request || !scroller.isResting() || idle < kSnapDelay) {
        return;
    }

    const double position = scroller.getOffset();
    double target = std::clamp(static_cast<double>(points.front()), 0.0, scroller.getMaximum());
    for (const float point : points) {
        const double candidate = std::clamp(static_cast<double>(point), 0.0, scroller.getMaximum());
        if (std::fabs(candidate - position) < std::fabs(target - position)) {
            target = candidate;
        }
    }

    if (std::fabs(target - position) > kSettleDistance) {
        scroller.animateTo(target);
    }
}

} // namespace haylen::ui
