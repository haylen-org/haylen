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
#include "ui/ScrollFocus.hpp"
#include "ui/ScrollStretch.hpp"

namespace haylen::ui {

void Scroll::describe(KindBuilder<Scroll>& builder) {
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    builder.name("Scroll").parts({"scrollbar"}).event<ScrollStarted>().event<OffsetChanged>().event<ScrollEnded>();
    builder.property<&Scroll::scrollbarShown>("scrollbar", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.choice<&Scroll::axis>("axis", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.choice<&Scroll::snap>("snap", {.flags = inspected});
    builder.choice<&Scroll::physics>("scrollPhysics", {.flags = inspected});
    builder.property<&Scroll::penScrolls>("penScrolls", {.flags = inspected});
    builder.property<&Scroll::fill>("fill", {.invalidation = Invalidation::kLayout, .flags = inspected});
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

const Component* Scroll::findNode(const Component& root, std::string_view nodeId) {
    for (const auto& child : root.getChildren()) {
        if (child->getId() == nodeId) {
            return child.get();
        }

        if (const Component* found = findNode(*child, nodeId)) {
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
    const math::Vec2 size = visible.front()->measure(layout, Constraints::forWidth(isHorizontal() ? Constraints::kUnbounded : availableWidth));
    const float lane = isHorizontal() && scrollbarShown && size.x > availableWidth ? Scrollbar::getLane(layout.getContext(), true) : 0.0F;
    return {std::min(size.x, availableWidth), size.y + lane};
}

// The bar takes its lane while the child at the whole width is longer than the area, so the content never moves back and forth as the bar comes and goes. The child lies in the box the lane leaves at the start of its content, and the scroll moves it by its offset only as it draws.
void Scroll::arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) {
    Context& context = layout.getContext();
    auto visible = getLayoutChildren();
    Component* child = visible.empty() ? nullptr : visible.front();
    math::Vec2 size = child != nullptr ? child->measure(layout, Constraints::forWidth(isHorizontal() ? Constraints::kUnbounded : bounds.width)) : math::Vec2{};
    overflowing = scrollbarShown && (isHorizontal() ? size.x > bounds.width : size.y > bounds.height);
    const math::Rect2D content = overflowing ? Scrollbar::getContentBox(context, bounds, bounds, isHorizontal()) : bounds;
    contentBox = layout.roundEdges(content);
    if (child == nullptr) {
        return;
    }

    if (overflowing && !isHorizontal()) {
        size = child->measure(layout, Constraints::forWidth(content.width));
    }

    child->arrange(layout, place(layout, *child, size, content));
}

GestureInterest Scroll::getGestureInterest(const PointerEvent&) const {
    const bool scrolls = scroller.getMaximum() > 0.0;
    return {.scrollsHorizontally = isHorizontal() && scrolls, .scrollsVertically = !isHorizontal() && scrolls, .gliding = scroller.isGliding(), .penScrolls = penScrolls};
}

// The scroll is an area of the display list of its GUI: its content draws inside its clip, moved by its offset, and the focus that lands on a control inside it brings the control into view as the content drew.
void Scroll::render(Context& context, const math::Rect2D& bounds) {
    if (bounds.isEmpty()) {
        return;
    }

    auto visible = getLayoutChildren();
    Component* child = visible.empty() ? nullptr : visible.front();
    const math::Rect2D box = contentBox.translated(getBounds().getMin() - getLayoutBounds().getMin());
    const LayoutContext layout(context);
    const math::Rect2D arranged = child != nullptr ? layout.roundEdges(child->getArrangedRect()) : math::Rect2D{};
    const bool mirrored = isMirrored(context);
    const float view = isHorizontal() ? box.width : box.height;
    const ItemStack::Id area = context.getId("##scroll");

    // The part of the area that the on-screen keyboard covers joins the end of the content, so what lies under the keyboard scrolls above it.
    const float cover = isHorizontal() ? 0.0F : context.getBackend().getKeyboardCover(box);
    scroller.setPhysics(context.getScrollPhysics(physics, true), context.getScrollPhysics(physics, false), snap != ScrollSnap::None, true);
    scroller.setScreen(context.getBackend().getPointsPerUnit(), context.getBackend().getFlingLimits());
    scroller.setRange(std::max(0.0F, (isHorizontal() ? arranged.width : arranged.height + cover) - view), view);
    if (restoredOffset) {
        scroller.jumpTo(*std::exchange(restoredOffset, std::nullopt));
    }

    followReveal(context);

    // The wheel, the finger and an item dragged near an end move the content along the axis, and the bar takes the pointer in its lane before the content does. A mirrored scroll starts at its right end, so its offset counts from there while the wheel counts from the left.
    const bool underPointer = getPointerState().isOver();
    const double position = mirrored ? scroller.getMaximum() - scroller.getOffset() : scroller.getOffset();
    const Context::WheelScroll wheel = context.takeWheel(area, bounds, isHorizontal(), position, scroller.getMaximum(), underPointer);
    const bool wheeled = wheel.motion != Context::WheelScroll::Motion::None;
    scroller.follow(wheel, mirrored ? 1.0 : -1.0);

    if (wheeled) {
        request.reset();
    }

    if (const float edge = context.takeEdgeScroll(area, bounds, isHorizontal(), position, scroller.getMaximum()); edge != 0.0F) {
        scroller.jumpTo(scroller.getOffset() + static_cast<double>(mirrored ? -edge : edge));
        request.reset();
    }

    if (finger.follow(context, scroller, area, bounds, isHorizontal(), underPointer, mirrored)) {
        request.reset();
    }

    landRelease();
    if (ScrollFocus::follow(context, scroller, area, mirrored)) {
        request.reset();
        idle = 0.0F;
    }

    if (overflowing) {
        if (const std::optional<double> offset = scrollbar.interact(context, bounds, isHorizontal(), mirrored, scroller.getOffset(), scroller.getMaximum(), view)) {
            scroller.jumpTo(*offset);
            request.reset();
        }
    }

    const bool touched = (underPointer && (wheeled || context.getBackend().getPointer().isDown())) || context.getItems().getActive() != 0;
    idle = touched ? 0.0F : idle + context.getDeltaSeconds();
    scroller.update(context.getDeltaSeconds());

    // The content draws moved back by the offset on the pixels of the screen, so it moves smoothly and goes past an end or stretches there.
    const double offset = ScrollStretch::getShownOffset(scroller);
    const float applied = isHorizontal() ? layout.roundX(static_cast<float>(offset)) : layout.roundY(static_cast<float>(offset));
    const math::Vec2 translation = isHorizontal() ? math::Vec2{mirrored ? applied : -applied, 0.0F} : math::Vec2{0.0F, -applied};
    const math::Vec2 origin = (mirrored ? math::Vec2{box.getRight(), box.y} : box.getMin()) + translation;

    // The child draws only inside the box the lane leaves, faded along the edges it continues past.
    FocusNavigator& focus = context.getFocus();
    const std::size_t firstTarget = focus.getTargetCount();
    double room = 0.0;
    points.clear();
    if (child != nullptr) {
        const double shownOffset = std::clamp(offset, 0.0, scroller.getMaximum());
        context.pushClip(box);
        context.getAccessibility().clipChildren(context, -translation);
        const double rest = scroller.getMaximum() - shownOffset;
        const ScrollFade::Rows rows = getRows(*child, box, translation);
        room = rows.getRoom(context);
        const bool faded = ScrollFade::begin(context, rows.getFadedArea(context), isHorizontal(), mirrored ? rest : shownOffset, mirrored ? shownOffset : rest);
        const bool stretched = ScrollStretch::begin(context, scroller, box, isHorizontal(), mirrored);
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

        listSnapPoints(*child, view, mirrored);
    }

    const double drawnPosition = mirrored ? scroller.getMaximum() - scroller.getOffset() : scroller.getOffset();
    if (const std::optional<double> revealed = focus.revealIn(firstTarget, box, isHorizontal(), drawnPosition, scroller.getMaximum(), room)) {
        scroller.jumpTo(mirrored ? scroller.getMaximum() - *revealed : *revealed);
        request.reset();
    }

    const ScrollFocus::Area shownArea{.id = area, .view = box, .firstTarget = firstTarget, .horizontal = isHorizontal(), .mirrored = mirrored};
    if (ScrollFocus::reveal(context, scroller, shownArea)) {
        request.reset();
    }

    ScrollFocus::add(context, scroller, shownArea);

    // A scroll without motion jumps to its node until the node stays where it shows. The way that its content still goes tells the scrolls around it where the node ends.
    ahead = {};
    if (request) {
        const std::optional<double> target = findTarget(*request, origin, view, mirrored);
        const bool reached = target && std::fabs(*target - scroller.getOffset()) <= kSettleDistance;
        if (target) {
            const auto way = static_cast<float>(*target - offset);
            ahead = isHorizontal() ? math::Vec2{mirrored ? way : -way, 0.0F} : math::Vec2{0.0F, -way};
        }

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
    report(context);

    // The content that moves, a scroll that a request still aims and a snap that waits for the content to rest keep the frames coming.
    if (scroller.isMoving() || request || (snap != ScrollSnap::None && idle < kSnapDelay)) {
        context.requestFrame();
    }

    const Scrollbar::Look look = overflowing ? scrollbar.getLook(getBounds().getMin() - getLayoutBounds().getMin(), 1.0F) : Scrollbar::Look{.alpha = 0.0F};
    if (look != barLook) {
        barLook = look;
        invalidateHighlight();
    }
}

// The items of the child are the rows of the area, where the scroll moves them in this frame.
ScrollFade::Rows Scroll::getRows(const Component& child, const math::Rect2D& box, math::Vec2 translation) const {
    ScrollFade::Rows rows(box, isHorizontal());
    const math::Vec2 moved = box.getMin() - contentBox.getMin() + translation;
    for (const auto& item : child.getChildren()) {
        if (item->getCommon().visible) {
            rows.add(item->getLayoutBounds().translated(moved));
        }
    }

    return rows;
}

void Scroll::paint(PaintContext&, Painter& painter) {
    painter.drawChildren();
    painter.drawLayer(PaintLayer::Highlight);
}

void Scroll::paintHighlight(PaintContext& paintContext, Painter& painter) {
    Scrollbar::paintLook(painter, paintContext.getContext(), barLook);
}

bool Scroll::isMirrored(const Context& context) const noexcept {
    return isHorizontal() && context.isRightToLeft();
}

// The child spans the scrolling axis at its measured length, or at least the length of the area when the scroll fills, and stretches across the other axis within its size bounds, or sits there at the alignment it sets. A mirrored scroll places it from the right.
math::Rect2D Scroll::place(const LayoutContext& layout, Component& child, math::Vec2 size, const math::Rect2D& view) const {
    const Alignment alignment = child.getCommon().align.value_or(Alignment::Stretch);
    if (isHorizontal()) {
        const float height = alignment == Alignment::Stretch ? std::min(child.clampHeight(view.height), view.height) : std::min(size.y, view.height);
        const float length = fill ? std::max(size.x, view.width) : size.x;
        return {isMirrored(layout.getContext()) ? view.getRight() - length : view.x, layout.alignY(alignment, view.y, view.height, height), length, height};
    }

    const float width = alignment == Alignment::Stretch ? std::min(child.clampWidth(view.width), view.width) : std::min(size.x, view.width);
    return {layout.alignX(alignment, view.x, view.width, width), view.y, width, fill ? std::max(size.y, view.height) : size.y};
}

// A node scrolls only as far as it needs to show whole with `nearest`, and aligns its start, middle or end with the view otherwise. The node counts from where the start of the content drew in this frame, at the place where the scrolls inside this one that still move toward it leave it, so this one moves no farther than the node needs at the end.
std::optional<double> Scroll::findTarget(const Request& value, math::Vec2 origin, double view, bool mirrored) const {
    if (value.offset) {
        return std::clamp(static_cast<double>(*value.offset), 0.0, scroller.getMaximum());
    }

    const Component* node = findNode(*this, value.node);
    if (node == nullptr || !node->getCommon().visible) {
        return std::nullopt;
    }

    math::Rect2D area = node->getBounds();
    for (const Component* above = node->getParent(); above != nullptr && above != this; above = above->getParent()) {
        if (const auto* inner = dynamic_cast<const Scroll*>(above)) {
            area = area.translated(inner->ahead);
        }
    }

    const double along = mirrored ? origin.x - area.getRight() : area.x - origin.x;
    const double position = isHorizontal() ? along : area.y - origin.y;
    const double length = isHorizontal() ? area.width : area.height;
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

// The first frame only learns where the content lies.
void Scroll::report(Context& context) {
    const double offset = scroller.getOffset();
    const bool scrolling = finger.isDragging() || !scroller.isResting();
    if (scrolling && !moving && isListening(Notice::ScrollStart)) {
        context.emit(*this, ScrollStarted{.offset = static_cast<float>(reportedOffset.value_or(offset))});
    }

    if (reportedOffset && *reportedOffset != offset && isListening(Notice::OffsetChange)) {
        context.emit(*this, OffsetChanged{.offset = static_cast<float>(offset), .maxOffset = static_cast<float>(scroller.getMaximum())});
    }

    if (moving && !scrolling && isListening(Notice::ScrollEnd)) {
        context.emit(*this, ScrollEnded{.offset = static_cast<float>(offset)});
    }

    moving = scrolling;
    reportedOffset = offset;
}

// Content that comes to rest off its places without a release, such as under a wheel, glides to the nearest one.
void Scroll::settle() {
    if (points.empty() || finger.isDragging() || request || !scroller.isResting() || idle < kSnapDelay) {
        return;
    }

    const double target = findSnapPoint(scroller.getOffset());
    if (std::fabs(target - scroller.getOffset()) > kSettleDistance) {
        scroller.animateTo(target);
    }
}

void Scroll::listSnapPoints(const Component& child, float view, bool mirrored) {
    if (snap == ScrollSnap::None) {
        return;
    }

    if (snap == ScrollSnap::Page) {
        const auto length = static_cast<double>(view);
        for (double page = 0.0; length > 0.0 && page < scroller.getMaximum() + length; page += length) {
            points.push_back(static_cast<float>(page));
        }

        return;
    }

    for (const auto& item : child.getChildren()) {
        const math::Rect2D& placed = item->getLayoutBounds();
        if (!item->getCommon().visible || placed.isEmpty()) {
            continue;
        }

        const float along = mirrored ? contentBox.getRight() - placed.getRight() : placed.x - contentBox.x;
        const float start = isHorizontal() ? along : placed.y - contentBox.y;
        const float length = isHorizontal() ? placed.width : placed.height;
        points.push_back(snap == ScrollSnap::Center ? start + (length - view) * 0.5F : start);
    }
}

// Content that a finger lets go glides on to the item nearest to where its speed takes it, and a flick reaches at least the next one, while pages turn one at a time however far the speed goes. A release that goes on past an end stays as it is, so the content stretches there or hands its speed to the area around it.
void Scroll::landRelease() {
    const double landing = scroller.getLanding();
    if (!scroller.takeRelease() || points.empty() || request || landing < 0.0 || landing > scroller.getMaximum()) {
        return;
    }

    const int flick = scroller.getFlick();
    double target = findSnapPoint(snap == ScrollSnap::Page ? scroller.getOffset() : landing);
    if (flick != 0 && (target - scroller.getOffset()) * flick <= kSettleDistance) {
        target = findNextSnapPoint(flick);
    }

    scroller.land(target);
}

double Scroll::findSnapPoint(double offset) const {
    double nearest = std::clamp(static_cast<double>(points.front()), 0.0, scroller.getMaximum());
    for (const float point : points) {
        const double candidate = std::clamp(static_cast<double>(point), 0.0, scroller.getMaximum());
        if (std::fabs(candidate - offset) < std::fabs(nearest - offset)) {
            nearest = candidate;
        }
    }

    return nearest;
}

double Scroll::findNextSnapPoint(int direction) const {
    const double offset = scroller.getOffset();
    double next = direction > 0 ? scroller.getMaximum() : 0.0;
    for (const float point : points) {
        const double candidate = std::clamp(static_cast<double>(point), 0.0, scroller.getMaximum());
        const bool beyond = (candidate - offset) * direction > kSettleDistance;
        if (beyond && std::fabs(candidate - offset) < std::fabs(next - offset)) {
            next = candidate;
        }
    }

    return next;
}

} // namespace haylen::ui
