#include "ui/components/media/ImageView.hpp"

#include <algorithm>
#include <cmath>

#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/input/PointerFrame.hpp"
#include "haylen/ui/input/PointerState.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void ImageView::describe(KindBuilder<ImageView>& builder) {
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    builder.name("ImageView");
    builder.event<Zoomed>();
    builder.event<Pointed>();
    builder.property<&ImageView::image>("image", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility, .flags = inspected});
    builder.choice<&ImageView::fit>("fit", {.invalidation = Invalidation::kPaint, .flags = inspected});
    builder.choice<&ImageView::channel>("channel", {.invalidation = Invalidation::kPaint, .flags = inspected});
    builder.property<&ImageView::zoom>("zoom", {.invalidation = Invalidation::kPaint | Invalidation::kAccessibility, .minimum = 1.0, .maximum = kMaxZoom, .flags = {.animate = true, .inspect = true}, .player = true});
    builder.property<&ImageView::text>("text", {.invalidation = Invalidation::kAccessibility});
}

math::Vec2 ImageView::measureContent(LayoutContext& layout, const Constraints&) {
    return layout.getContext().getImageSize(image);
}

// A press drags the image while it is larger than the view, and is a tap otherwise.
GestureInterest ImageView::getGestureInterest(const PointerEvent&) const {
    const math::Rect2D shown = getShown(drawnBounds);
    return {.tap = true, .claim = shown.width > drawnBounds.width + 0.5F || shown.height > drawnBounds.height + 0.5F};
}

void ImageView::render(Context& context, const math::Rect2D& bounds) {
    drawnBounds = bounds;
    natural = context.getImageSize(image);
    if (natural.x <= 0.0F || natural.y <= 0.0F) {
        return;
    }

    const Widgets::Interaction state = Widgets::interact(context, bounds, 0.0F, "##imageView");
    followZoom(context, bounds);
    followDrag(bounds);
    if (const std::optional<FocusDirection> direction = takeFocusDirection(context)) {
        followKeys(context, bounds, *direction);
    }

    if (takeFocusRequest()) {
        Widgets::focusItem(context, state.id, state.bounds);
    }

    keepInView(bounds);
    followPointer(context, bounds);
    const math::Vec2 shownCenter = center.value_or(natural * 0.5F);
    if (zoom != paintedZoom || shownCenter != paintedCenter) {
        paintedZoom = zoom;
        paintedCenter = shownCenter;
        invalidatePaint();
    }
}

float ImageView::getScale(const math::Rect2D& bounds) const noexcept {
    if (natural.x <= 0.0F || natural.y <= 0.0F) {
        return 0.0F;
    }

    const float across = bounds.width / natural.x;
    const float down = bounds.height / natural.y;
    const float fitted = fit == Fit::Contain ? std::min(across, down) : std::max(across, down);
    return fitted * static_cast<float>(zoom);
}

math::Rect2D ImageView::getShown(const math::Rect2D& bounds) const noexcept {
    const float scale = getScale(bounds);
    const math::Vec2 middle = center.value_or(natural * 0.5F);
    const math::Vec2 origin = bounds.getCenter() - middle * scale;
    return {origin.x, origin.y, natural.x * scale, natural.y * scale};
}

math::Vec2 ImageView::toImage(const math::Rect2D& bounds, math::Vec2 point) const noexcept {
    const float scale = getScale(bounds);
    return center.value_or(natural * 0.5F) + (point - bounds.getCenter()) / scale;
}

// The vertical wheel and the trackpad zoom in as they scroll up and out as they scroll down, around the place under the pointer and gliding between the steps of a wheel, while a zoom that the app sets shows at once around the middle of the view.
void ImageView::followZoom(Context& context, const math::Rect2D& bounds) {
    const double length = std::log2(kMaxZoom) * kZoomDoubling;
    zoomWheel.setRange(length, length);
    if (zoom != wheelZoom && zoomWheel.isResting()) {
        zoomWheel.jumpTo(std::log2(zoom) * kZoomDoubling);
        wheelZoom = zoom;
        zoomAnchor.reset();
    }

    const ItemStack::Id id = context.getId("##zoom");
    const double before = zoomWheel.getOffset();
    const Context::WheelScroll wheel = context.takeWheel(id, bounds, false, length - before, length, getPointerState().isOver());
    zoomWheel.follow(wheel, 1.0, context.getDeltaSeconds());
    zoomWheel.update(context.getDeltaSeconds());
    if (zoomWheel.isMoving()) {
        context.requestFrame();
    }

    if (zoomWheel.getOffset() == before) {
        return;
    }

    const std::optional<math::Vec2> position = context.getBackend().getPointer().getPosition();
    if (wheel.motion != Context::WheelScroll::Motion::None && position) {
        zoomAnchor = *position;
    }

    wheelZoom = std::clamp(std::exp2(zoomWheel.getOffset() / kZoomDoubling), 1.0, kMaxZoom);
    if (wheelZoom != zoom) {
        zoomAround(bounds, wheelZoom, zoomAnchor.value_or(bounds.getCenter()));
        context.emit(*this, Zoomed{.zoom = zoom});
    }
}

// The image follows the pointer that holds it by the distance the pointer moved since the last frame.
void ImageView::followDrag(const math::Rect2D& bounds) {
    const std::optional<PointerState::Press>& press = getPointerState().getPress();
    if (!press || !press->isHeld()) {
        grabbed.reset();
        return;
    }

    if (press->began || !grabbed) {
        grabbed = press->position;
        return;
    }

    const float scale = getScale(bounds);
    if (scale > 0.0F) {
        center = center.value_or(natural * 0.5F) - (press->position - *grabbed) / scale;
    }

    grabbed = press->position;
}

// The pixel under a mouse, or under the pointer that holds the view, is reported once each time it changes.
void ImageView::followPointer(Context& context, const math::Rect2D& bounds) {
    const std::optional<PointerState::Press>& press = getPointerState().getPress();
    std::optional<math::Vec2> position;
    if (press && press->isHeld()) {
        position = press->position;
    } else if (getPointerState().isHovered()) {
        position = context.getBackend().getPointer().getPosition();
    }

    if (!position || !bounds.contains(*position) || !getShown(bounds).contains(*position)) {
        pointed.reset();
        return;
    }

    const math::Vec2 point = toImage(bounds, *position);
    const math::Vec2 pixel{std::clamp(std::floor(point.x), 0.0F, natural.x - 1.0F), std::clamp(std::floor(point.y), 0.0F, natural.y - 1.0F)};
    if (pointed == pixel) {
        return;
    }

    pointed = pixel;
    context.emit(*this, Pointed{.x = static_cast<int>(pixel.x), .y = static_cast<int>(pixel.y)});
}

// The arrows move the image by a share of the view in their direction.
void ImageView::followKeys(Context& context, const math::Rect2D& bounds, FocusDirection direction) {
    const float scale = getScale(bounds);
    if (scale <= 0.0F) {
        return;
    }

    const math::Vec2 step = bounds.getSize() * kKeyStep / scale;
    math::Vec2 moved = center.value_or(natural * 0.5F);
    if (direction == FocusDirection::Left || direction == FocusDirection::Right) {
        moved.x += static_cast<float>(Widgets::getStep(context, direction)) * step.x;
    } else {
        moved.y += direction == FocusDirection::Down ? step.y : -step.y;
    }

    center = moved;
    context.playSound(Theme::Sound::Step);
}

void ImageView::zoomAround(const math::Rect2D& bounds, double value, math::Vec2 anchor) {
    const math::Vec2 held = toImage(bounds, anchor);
    zoom = std::clamp(value, 1.0, kMaxZoom);
    const float scale = getScale(bounds);
    if (scale > 0.0F) {
        center = held - (anchor - bounds.getCenter()) / scale;
    }
}

void ImageView::keepInView(const math::Rect2D& bounds) noexcept {
    const float scale = getScale(bounds);
    if (scale <= 0.0F) {
        return;
    }

    math::Vec2 kept = center.value_or(natural * 0.5F);
    const math::Vec2 half = bounds.getSize() * 0.5F / scale;
    kept.x = natural.x * scale <= bounds.width ? natural.x * 0.5F : std::clamp(kept.x, half.x, natural.x - half.x);
    kept.y = natural.y * scale <= bounds.height ? natural.y * 0.5F : std::clamp(kept.y, half.y, natural.y - half.y);
    center = kept;
}

bool ImageView::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Image;
    element.label.assign(context.getText(text));
    Typography::appendNumber(element.value, zoom * 100.0, 0);
    element.value += '%';
    return true;
}

// The image draws clipped to the view, at most as large as `kMaxRaster` pixels for a vector image, and one channel tints it to that channel alone.
void ImageView::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    const math::Rect2D shown = getShown(bounds);
    if (shown.width <= 0.0F || shown.height <= 0.0F) {
        return;
    }

    const float raster = std::min(1.0F, kMaxRaster / std::max(shown.width, shown.height));
    const graphics::Texture texture = context.getImage(image, shown.getSize() * raster);
    math::Color tint = math::Color::white();
    tint.r = channel == Channel::All || channel == Channel::Red ? 1.0F : 0.0F;
    tint.g = channel == Channel::All || channel == Channel::Green ? 1.0F : 0.0F;
    tint.b = channel == Channel::All || channel == Channel::Blue ? 1.0F : 0.0F;
    painter.pushClip(bounds);
    painter.drawImage(texture, shown, tint);
    painter.popClip();
}

} // namespace haylen::ui
