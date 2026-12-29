#include "ui/editing/TextHandles.hpp"

#include <algorithm>
#include <numbers>
#include <utility>

namespace haylen::ui {

void TextHandles::hide() noexcept {
    shown = false;
    count = 0;
    lifted = false;
    release();
}

// A selection keeps both handles while one of them drags, also when its ends meet, so the handle under the finger never goes away in the middle of the drag.
void TextHandles::place(const Field& field) {
    placed = field;
    count = 0;
    if (!shown) {
        return;
    }

    const bool selected = field.start.getMin() != field.end.getMin();
    const bool selecting = selected || dragged == Handle::Start || dragged == Handle::End;
    if (selecting) {
        add(Handle::Start, field.start);
        add(Handle::End, field.end);
    } else if (style == Style::Standard) {
        add(Handle::Caret, field.start);
    }
}

// An end outside the area that shows the text, such as one scrolled away, has no handle.
void TextHandles::add(Handle handle, const math::Rect2D& caret) {
    if (placed.clip.intersects(caret.expanded(0.5F))) {
        shapes[count] = makeShape(handle, caret);
        ++count;
    }
}

std::optional<TextHandles::Handle> TextHandles::hitTest(math::Vec2 point) const {
    std::optional<Handle> found;
    float nearest = 0.0F;
    for (const Shape& shape : getShapes()) {
        if (!shape.area.contains(point)) {
            continue;
        }

        const float distance = (shape.center - point).getLengthSquared();
        if (!found || distance < nearest) {
            found = shape.handle;
            nearest = distance;
        }
    }

    return found;
}

void TextHandles::press(Handle handle, math::Vec2 point) {
    const math::Rect2D& caret = handle == Handle::End ? placed.end : placed.start;
    dragged = handle;
    grab = caret.getCenter() - point;
    finger = point;
    moved = false;
    started = true;
    lifted = false;
}

void TextHandles::drag(math::Vec2 point) {
    if (!dragged || point == finger) {
        return;
    }

    finger = point;
    moved = true;
}

void TextHandles::release() noexcept {
    dragged.reset();
    moved = false;
    started = false;
}

void TextHandles::letGo() noexcept {
    lifted = dragged == Handle::Start || dragged == Handle::End;
    release();
}

bool TextHandles::takeLetGo() noexcept {
    return std::exchange(lifted, false);
}

std::optional<TextHandles::Target> TextHandles::takeTarget() noexcept {
    if (!dragged || !moved) {
        return std::nullopt;
    }

    const Target target{.handle = *dragged, .point = finger + grab, .first = started};
    moved = false;
    started = false;
    return target;
}

// The loupe shows the line of the end that moves, centered where the finger names along it within the text that shows, and slides along the edges of the screen instead of leaving it. A line too close to the top of the screen shows its loupe under its handles.
std::optional<TextHandles::Loupe> TextHandles::getLoupe(const math::Rect2D& screen) const {
    if (!dragged) {
        return std::nullopt;
    }

    const math::Vec2 named = finger + grab;
    const math::Vec2 focus{std::clamp(named.x, placed.clip.x, std::max(placed.clip.x, placed.clip.getRight())), placed.moving.getCenter().y};
    const float left = std::clamp(focus.x - kLoupeSize.x * 0.5F, screen.x, std::max(screen.x, screen.getRight() - kLoupeSize.x));
    float top = placed.moving.y - kLoupeGap - kLoupeSize.y;
    if (top < screen.y) {
        top = placed.moving.getBottom() + kTouchTarget;
    }

    const float radius = style == Style::Apple ? kLoupeSize.y * 0.5F : kStandardLoupeRadius;
    return Loupe{.frame = {left, top, kLoupeSize.x, kLoupeSize.y}, .radius = radius, .focus = focus, .zoom = kLoupeZoom};
}

// The knob of an Apple handle sits on the line of its end, above the start and below the end. A standard drop hangs under its end, beside it for an end of a selection and right under it for the caret, whose drop turns its point up.
TextHandles::Shape TextHandles::makeShape(Handle handle, const math::Rect2D& caret) const {
    const float middle = caret.getCenter().x;
    Shape shape{.handle = handle};
    if (style == Style::Apple) {
        shape.radius = kAppleKnobRadius;
        shape.stem = {middle - kAppleStemWidth * 0.5F, caret.y, kAppleStemWidth, caret.height};
        shape.center = {middle, handle == Handle::Start ? caret.y - shape.radius : caret.getBottom() + shape.radius};
    } else {
        shape.radius = kStandardKnobRadius;
        const float side = handle == Handle::Start ? -shape.radius : handle == Handle::End ? shape.radius : 0.0F;
        const float drop = handle == Handle::Caret ? shape.radius * std::numbers::sqrt2_v<float> : shape.radius;
        shape.center = {middle + side, caret.getBottom() + drop};
    }

    const float half = kTouchTarget * 0.5F;
    const float top = style == Style::Standard ? caret.getBottom() : shape.center.y - half;
    shape.area = {shape.center.x - half, top, kTouchTarget, kTouchTarget};
    return shape;
}

} // namespace haylen::ui
