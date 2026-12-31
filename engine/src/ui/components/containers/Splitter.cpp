#include "ui/components/containers/Splitter.hpp"

#include <algorithm>
#include <numeric>
#include <optional>
#include <utility>

#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/input/PointerState.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "haylen/ui/style/ComponentStyle.hpp"
#include "haylen/ui/style/Corners.hpp"
#include "haylen/ui/style/Paint.hpp"
#include "haylen/ui/style/PartStyle.hpp"
#include "haylen/ui/style/StyleKey.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void Splitter::describe(KindBuilder<Splitter>& builder) {
    builder.name("Splitter").parts({"handle"}).event<Resized>().event<Collapsed>();
    builder.custom<&Splitter::readSizes, &Splitter::writeSizes>("sizes", {.invalidation = Invalidation::kLayout, .player = true});
    builder.custom<&Splitter::readMinSizes, &Splitter::writeMinSizes>("minSizes", {.invalidation = Invalidation::kLayout});
    builder.choice<&Splitter::axis>("axis", {.invalidation = Invalidation::kLayout, .flags = {.inspect = true}});
    builder.property<&Splitter::collapse>("collapse", {.invalidation = Invalidation::kLayout, .min = 0.0, .max = kMaxLength, .flags = {.inspect = true}});
    builder.choice<&Splitter::handleLook>("handle", {.invalidation = Invalidation::kPaint, .flags = {.inspect = true}});
}

bool Splitter::isLength(const core::Json& value) {
    return value.is_number() && value.get<double>() >= 0.0 && value.get<double>() <= kMaxLength;
}

void Splitter::readSizes(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* listed = reader.take(name, what);
    if (listed == nullptr) {
        return;
    }

    if (!PropertyReader::isList(*listed) || listed->size() > kMaxPanes || !std::ranges::all_of(*listed, &Splitter::isLength)) {
        reader.fail(name, "must be a list of numbers that are not negative, the share of each pane");
    }

    sizes.clear();
    for (const core::Json& entry : *listed) {
        sizes.push_back(entry.get<float>());
    }
}

core::Json Splitter::writeSizes(std::string_view) const {
    return sizes.empty() ? core::Json() : core::Json(sizes);
}

void Splitter::readMinSizes(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* listed = reader.take(name, what);
    if (listed == nullptr) {
        return;
    }

    if (!PropertyReader::isList(*listed) || listed->size() > kMaxPanes || !std::ranges::all_of(*listed, &Splitter::isLength)) {
        reader.fail(name, "must be a list of lengths that are not negative, the minimum size of each pane");
    }

    minSizes.clear();
    for (const core::Json& entry : *listed) {
        minSizes.push_back(entry.get<float>());
    }
}

core::Json Splitter::writeMinSizes(std::string_view) const {
    return minSizes.empty() ? core::Json() : core::Json(minSizes);
}

bool Splitter::usesFocusDirection(FocusDirection direction) const noexcept {
    if (collapsed || handleCount == 0) {
        return false;
    }

    const bool vertical = isVertical();
    const bool upOrDown = direction == FocusDirection::Up || direction == FocusDirection::Down;
    if (upOrDown == vertical) {
        return true;
    }

    const bool previous = vertical ? direction == (rightToLeft ? FocusDirection::Right : FocusDirection::Left) : direction == FocusDirection::Up;
    return previous ? focusedHandle > 0 : focusedHandle + 1 < handleCount;
}

Component* Splitter::findFirstPane() const {
    auto panes = getLayoutChildren();
    return panes.begin() != panes.end() ? *panes.begin() : nullptr;
}

// A pane without a minimum size of the splitter keeps the minimum size of its own node along the axis.
float Splitter::getMinSize(const Component& pane, std::size_t index) const {
    if (index < minSizes.size()) {
        return minSizes[index];
    }

    return isVertical() ? pane.getCommon().minHeight : pane.getCommon().minWidth;
}

float Splitter::getWeight(std::size_t index, float fallback) const noexcept {
    return index < sizes.size() ? sizes[index] : fallback;
}

void Splitter::shareRoom(Context& context, float span) {
    const math::Vec2 density = context.getBackend().getDensity();
    pixelDensity = isVertical() ? density.y : density.x;
    lengths.clear();
    minimums.clear();
    for (const Component* pane : getLayoutChildren()) {
        minimums.push_back(getMinSize(*pane, minimums.size()));
    }

    const std::size_t count = minimums.size();
    handleCount = count > 0 ? count - 1 : 0;
    focusedHandle = std::min(focusedHandle, handleCount > 0 ? handleCount - 1 : 0);
    if (count == 0) {
        return;
    }

    const float gutter = context.getMetric(Theme::Metric::SplitterSize);
    const float room = std::max(0.0F, span - gutter * static_cast<float>(handleCount));
    const float least = std::accumulate(minimums.begin(), minimums.end(), 0.0F);
    const float fallback = sizes.empty() ? 1.0F : std::accumulate(sizes.begin(), sizes.end(), 0.0F) / static_cast<float>(sizes.size());
    lengths.assign(count, 0.0F);
    held.assign(count, false);

    // A room too small for every minimum shrinks the panes by their minimum sizes alike.
    if (least >= room) {
        for (std::size_t index = 0; index < count; ++index) {
            lengths[index] = least > 0.0F ? minimums[index] * room / least : room / static_cast<float>(count);
        }
    } else {
        // A pane whose share falls under its minimum size keeps that size, and the panes that are free share the rest again by their weights.
        bool changed = true;
        while (changed) {
            changed = false;
            float freeRoom = room;
            float freeWeight = 0.0F;
            for (std::size_t index = 0; index < count; ++index) {
                if (held[index]) {
                    freeRoom -= minimums[index];
                } else {
                    freeWeight += getWeight(index, fallback);
                }
            }

            for (std::size_t index = 0; index < count; ++index) {
                if (held[index]) {
                    lengths[index] = minimums[index];
                    continue;
                }

                lengths[index] = freeWeight > 0.0F ? freeRoom * getWeight(index, fallback) / freeWeight : 0.0F;
                if (lengths[index] < minimums[index]) {
                    held[index] = true;
                    changed = true;
                }
            }
        }
    }

    // Every pane takes whole pixels of the screen and the last pane takes what the others leave, so the panes fill the room exactly.
    float placed = 0.0F;
    for (std::size_t index = 0; index + 1 < count; ++index) {
        lengths[index] = LayoutContext::roundTo(lengths[index], pixelDensity);
        placed += lengths[index];
    }

    lengths.back() = std::max(0.0F, room - placed);
}

// Side by side, the panes measure at the shares of the width they draw at, which the splitter takes whole, or at their natural widths in an unbounded width such as the one of a horizontal scroll. Stacked, every pane takes the whole width and their heights add up. A collapsed splitter measures as its first pane.
math::Vec2 Splitter::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    settleCollapse(context);
    if (collapsed) {
        Component* first = findFirstPane();
        return first != nullptr ? first->measure(layout, constraints) : math::Vec2{};
    }

    const float availableWidth = constraints.getAvailableWidth();
    if (!isVertical() && availableWidth < Constraints::kUnbounded) {
        shareRoom(context, availableWidth);
        float height = 0.0F;
        std::size_t index = 0;
        for (Component* pane : getLayoutChildren()) {
            height = std::max(height, pane->measure(layout, Constraints::forWidth(lengths[index])).y);
            ++index;
        }

        return {availableWidth, height};
    }

    float along = 0.0F;
    float across = 0.0F;
    std::size_t count = 0;
    for (Component* pane : getLayoutChildren()) {
        const math::Vec2 size = pane->measure(layout, Constraints::forWidth(availableWidth));
        along += isVertical() ? size.y : size.x;
        across = std::max(across, isVertical() ? size.x : size.y);
        ++count;
    }

    along += count > 0 ? context.getMetric(Theme::Metric::SplitterSize) * static_cast<float>(count - 1) : 0.0F;
    return isVertical() ? math::Vec2{across, along} : math::Vec2{along, across};
}

// The panes follow each other from the start of the splitter, each with a gutter for its handle after it, and a collapsed splitter gives its first pane the whole of its bounds.
void Splitter::arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) {
    Context& context = layout.getContext();
    settleCollapse(context);
    compact = collapse.has_value() && bounds.width < *collapse;
    if (collapsed) {
        if (Component* first = findFirstPane()) {
            first->arrange(layout, bounds);
        }

        return;
    }

    shareRoom(context, isVertical() ? bounds.height : bounds.width);
    const float gutter = context.getMetric(Theme::Metric::SplitterSize);
    float offset = 0.0F;
    std::size_t index = 0;
    for (Component* pane : getLayoutChildren()) {
        const float length = lengths[index];
        const math::Rect2D area = isVertical() ? math::Rect2D{bounds.x, bounds.y + offset, bounds.width, length} : context.mirror({bounds.x + offset, bounds.y, length, bounds.height}, bounds);
        pane->arrange(layout, area);
        offset += length + gutter;
        ++index;
    }
}

math::Rect2D Splitter::getHandleRect(Context& context, const math::Rect2D& bounds, std::size_t index, float thickness) const {
    const float gutter = context.getMetric(Theme::Metric::SplitterSize);
    float start = gutter * static_cast<float>(index);
    for (std::size_t pane = 0; pane <= index && pane < lengths.size(); ++pane) {
        start += lengths[pane];
    }

    const float across = start + (gutter - thickness) * 0.5F;
    return isVertical() ? math::Rect2D{bounds.x, bounds.y + across, bounds.width, thickness} : context.mirror({bounds.x + across, bounds.y, thickness, bounds.height}, bounds);
}

float Splitter::getAlong(Context& context, const math::Rect2D& bounds, math::Vec2 point) const {
    if (isVertical()) {
        return point.y - bounds.y;
    }

    return context.isRightToLeft() ? bounds.getRight() - point.x : point.x - bounds.x;
}

bool Splitter::moveHandle(std::size_t index, float before, float pair) {
    // Two panes with less room than their minimum sizes stay as the layout shares it.
    const float lowest = minimums[index];
    const float highest = pair - minimums[index + 1];
    if (highest < lowest) {
        return false;
    }

    const float placed = std::clamp(LayoutContext::roundTo(before, pixelDensity), lowest, highest);
    if (placed == lengths[index] && pair - placed == lengths[index + 1]) {
        return false;
    }

    lengths[index] = placed;
    lengths[index + 1] = pair - placed;
    storeShares();
    invalidateLayout();
    return true;
}

// The shares that a move stores are the lengths of the panes over the room they fill, so every pane keeps its place until the room changes.
void Splitter::storeShares() {
    const float room = std::accumulate(lengths.begin(), lengths.end(), 0.0F);
    sizes.assign(lengths.size(), 1.0F / static_cast<float>(lengths.size()));
    if (room <= 0.0F) {
        return;
    }

    for (std::size_t index = 0; index < lengths.size(); ++index) {
        sizes[index] = lengths[index] / room;
    }
}

// The handles draw over the panes where the layout placed them, and a move of a handle places the panes again in the next frame. On a phone or a tablet the area that takes the pointer of a handle spans at least a touch target, and elsewhere it is the gutter between the panes.
void Splitter::render(Context& context, const math::Rect2D& bounds) {
    rightToLeft = context.isRightToLeft();
    announceCollapse(context);

    // The focus that the app asks for goes to the first handle, and a splitter without one lets it go.
    if (takeFocusRequest() && !collapsed && handleCount > 0) {
        focusedHandle = 0;
        focusMoved = true;
    }

    if (collapsed) {
        drag.reset();
        if (Component* first = findFirstPane()) {
            drawPane(context, *first);
        }

        return;
    }

    followFocus(context);
    for (Component* pane : getLayoutChildren()) {
        drawPane(context, *pane);
    }

    followHandles(context, bounds);
}

// Each pane cuts what it draws at its edges, so content wider than a pane never draws over the next pane or takes its pointer.
void Splitter::drawPane(Context& context, Component& pane) {
    context.pushClip(pane.getBounds());
    pane.draw(context);
    context.popClip();
}

void Splitter::followHandles(Context& context, const math::Rect2D& bounds) {
    const float gutter = context.getMetric(Theme::Metric::SplitterSize);
    const bool coarse = context.getConditions().has(StyleKey::Condition::CoarsePointer);
    const float reach = coarse ? std::max(gutter, context.getMetric(Theme::Metric::ControlHeight)) : gutter;
    std::optional<std::size_t> pressed;
    bool overHandle = false;
    for (std::size_t index = 0; index < handleCount; ++index) {
        const bool navigable = index == focusedHandle;

        context.pushId(static_cast<int>(index));
        const Widgets::Interaction state = Widgets::drag(context, getHandleRect(context, bounds, index, reach), 0.0F, "##handle", navigable);
        context.popId();

        if (index == focusedHandle && focusMoved) {
            Widgets::focusItem(context, state.id, state.bounds);
        }

        overHandle = overHandle || state.isHovered();
        if (state.isPressed()) {
            pressed = index;
        }
    }

    focusMoved = false;
    if (overHandle || pressed) {
        context.getBackend().setCursor(isVertical() ? platform::Window::Cursor::ResizeVertical : platform::Window::Cursor::ResizeHorizontal);
    }

    const std::optional<PointerState::Press>& press = getPointerState().getPress();
    if (pressed && press) {
        if (!drag || drag->handle != *pressed) {
            drag = Drag{.handle = *pressed, .start = getAlong(context, bounds, press->start), .before = lengths[*pressed], .after = lengths[*pressed + 1]};
            focusedHandle = *pressed;
        }

        const float moved = getAlong(context, bounds, press->position) - drag->start;
        drag->moved = moveHandle(drag->handle, drag->before + moved, drag->before + drag->after) || drag->moved;
        return;
    }

    if (drag && std::exchange(drag, std::nullopt)->moved) {
        context.emit(*this, Resized{.sizes = sizes});
    }
}

// An arrow along the axis moves the handle with the focus by a share of the room toward its side, and an arrow across the axis gives the focus to the handle before or after it.
void Splitter::followFocus(Context& context) {
    const std::optional<FocusDirection> direction = takeFocusDirection(context);
    if (!direction || handleCount == 0) {
        return;
    }

    const bool upOrDown = *direction == FocusDirection::Up || *direction == FocusDirection::Down;
    const int vertical = *direction == FocusDirection::Down ? 1 : -1;
    if (upOrDown != isVertical()) {
        const int step = isVertical() ? Widgets::getStep(context, *direction) : vertical;
        const std::size_t next = step < 0 ? focusedHandle - 1 : focusedHandle + 1;
        if ((step > 0 || focusedHandle > 0) && next < handleCount) {
            focusedHandle = next;
            focusMoved = true;
        }

        return;
    }

    const int step = isVertical() ? vertical : Widgets::getStep(context, *direction);
    const float room = std::accumulate(lengths.begin(), lengths.end(), 0.0F);
    const float before = lengths[focusedHandle];
    const float pair = before + lengths[focusedHandle + 1];
    if (moveHandle(focusedHandle, before + static_cast<float>(step) * kFocusStep * room, pair)) {
        context.emit(*this, Resized{.sizes = sizes});
    }
}

// The layout of the frame found the width of the splitter on the other side of its collapse width, so the app hears it now and the panes change in the next frame, after the update where the navigation of the app moves its screens.
void Splitter::announceCollapse(Context& context) {
    if (announcedFrame || compact == collapsed) {
        return;
    }

    announcedFrame = context.getFrame();
    announcedCollapsed = compact;
    context.emit(*this, Collapsed{.collapsed = compact});
    invalidateLayout();
    context.requestFrame();
}

void Splitter::settleCollapse(const Context& context) {
    if (!announcedFrame || context.getFrame() <= *announcedFrame) {
        return;
    }

    collapsed = announcedCollapsed;
    announcedFrame.reset();
}

// The line of each handle runs through the middle of its gutter, with a grip in its middle when the handle shows one, in the look of the `handle` part.
void Splitter::paintHighlight(PaintContext& paintContext, Painter& painter) {
    if (collapsed) {
        return;
    }

    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    const ResolvedStyle::Part& part = getPartStyle("handle");
    const float thickness = context.getMetric(Theme::Metric::BorderWidth);
    const float gripThickness = context.getMetric(Theme::Metric::SplitterSize) * 0.5F;
    const float gripLength = context.getMetric(Theme::Metric::ControlHeight);
    for (std::size_t index = 0; index < handleCount; ++index) {
        const math::Rect2D line = getHandleRect(context, bounds, index, thickness);
        const math::Vec2 end = isVertical() ? math::Vec2{line.getRight(), line.y} : math::Vec2{line.x, line.getBottom()};
        Widgets::line(painter, line.getPosition(), end, thickness, part.box.background.color);
        if (handleLook != Handle::Grip) {
            continue;
        }

        const math::Rect2D gutter = getHandleRect(context, bounds, index, gripThickness);
        const math::Vec2 center = gutter.getCenter();
        const float length = std::min(gripLength, isVertical() ? gutter.width : gutter.height);
        const math::Rect2D grip = isVertical() ? math::Rect2D{center.x - length * 0.5F, gutter.y, length, gutter.height} : math::Rect2D{gutter.x, center.y - length * 0.5F, gutter.width, length};
        Surfaces::drawBox(painter, context, grip, part);
    }
}

// The handles take the strong border color, and the accent while the person drags one.
void Splitter::writeDefaultStyle(Context& context, ComponentStyle& style) const {
    using State = InteractionState::State;
    Component::writeDefaultStyle(context, style);
    PartStyle& part = style.getPart("handle");
    part.getBase().box.background = std::vector<Paint>{Paint(Theme::Color::BorderStrong)};
    part.getBase().box.radius = Corners::all(context.getMetric(Theme::Metric::SplitterSize));
    part.getBlock(StyleKey::of(State::Pressed)).box.background = std::vector<Paint>{Paint(Theme::Color::Accent)};
}

} // namespace haylen::ui
