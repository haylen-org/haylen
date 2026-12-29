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
#include "ui/ScrollArbiter.hpp"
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
    builder.property<&ImageView::background>("background", {.invalidation = Invalidation::kPaint, .flags = inspected});
    builder.property<&ImageView::text>("text", {.invalidation = Invalidation::kAccessibility});
}

// The pixel under a pointer that rests reports again with its color in a new image.
void ImageView::completeProperties(const PropertyReader& reader) {
    if (reader.has("image")) {
        pointed.reset();
    }
}

math::Vec2 ImageView::measureContent(LayoutContext& layout, const Constraints&) {
    return layout.getContext().getImageSize(image);
}

// Two fingers pinch the view. The mouse and a precise pen drag the image while it is larger than the view, and a finger moves it along the axes it spills over, as it scrolls an area, so a drag along another axis scrolls the area around the view.
GestureInterest ImageView::getGestureInterest(const PointerEvent& down) const {
    const bool finger = down.isFingerLike();
    const bool across = isLargerAcross(viewBounds);
    const bool along = isLargerDown(viewBounds);
    return {.tap = true, .claim = !finger && (across || along), .scrollsHorizontally = finger && across, .scrollsVertically = finger && along, .pinches = true};
}

bool ImageView::isLargerAcross(const math::Rect2D& bounds) const noexcept {
    return getShown(bounds).width > bounds.width + 0.5F;
}

bool ImageView::isLargerDown(const math::Rect2D& bounds) const noexcept {
    return getShown(bounds).height > bounds.height + 0.5F;
}

void ImageView::render(Context& context, const math::Rect2D& bounds) {
    viewBounds = bounds;
    natural = context.getImageSize(image);
    if (natural.x <= 0.0F || natural.y <= 0.0F) {
        return;
    }

    const Widgets::Interaction state = Widgets::interact(context, bounds, 0.0F, "##imageView");
    followZoom(context, bounds);
    followPinch(context, bounds);
    followFinger(context, bounds);
    followDrag(bounds);
    if (const std::optional<FocusDirection> direction = takeFocusDirection(context)) {
        followKeys(context, bounds, *direction);
    }

    if (takeFocusRequest()) {
        Widgets::focusItem(context, state.id, state.bounds);
    }

    keepInView(bounds);
    followPointer(context, bounds);
    reportPixel(context);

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

    const ItemStack::Id zoomId = context.getId("##zoom");
    const double before = zoomWheel.getOffset();
    const Context::WheelScroll wheel = context.takeWheel(zoomId, bounds, false, length - before, length, getPointerState().isOver());
    zoomWheel.follow(wheel, 1.0);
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

// Two fingers scale the image by how much farther apart they are than in the last frame, around the middle between them, and move it with that middle. They hold the drag of the first finger along both axes, so no area around the view scrolls while they pinch.
void ImageView::followPinch(Context& context, const math::Rect2D& bounds) {
    const PointerState& state = getPointerState();
    if (!state.isPinched()) {
        pinched.reset();
        return;
    }

    const ItemStack::Id panId = context.getId("##pan");
    static_cast<void>(context.takeDrag(panId, bounds, true));
    static_cast<void>(context.takeDrag(panId, bounds, false));

    const std::array<math::Vec2, 2> fingers{state.getPress()->position, state.getPartner()->position};
    const std::optional<std::array<math::Vec2, 2>> last = pinched;
    pinched = fingers;
    if (!last) {
        return;
    }

    const float before = ((*last)[1] - (*last)[0]).getLength();
    const float after = (fingers[1] - fingers[0]).getLength();
    if (before <= 0.0F || after <= 0.0F) {
        return;
    }

    const math::Vec2 held = toImage(bounds, ((*last)[0] + (*last)[1]) * 0.5F);
    const double scaled = std::clamp(zoom * static_cast<double>(after / before), 1.0, kMaxZoom);
    const bool changed = scaled != zoom;
    zoom = scaled;
    placeAt(bounds, held, (fingers[0] + fingers[1]) * 0.5F);
    if (changed) {
        context.emit(*this, Zoomed{.zoom = zoom});
    }
}

// A finger that landed on the view moves the image once it travels past the slop along an axis that the image spills over, catching up with everything it travelled past the slop, and then follows the finger one to one.
void ImageView::followFinger(Context& context, const math::Rect2D& bounds) {
    const ScrollArbiter::Press& press = context.getBackend().getScrollArbiter().getPress();
    if (press.began) {
        fingerPressed = getPointerState().isOver();
        fingerDragging = false;
    }

    if (!press.down || !press.touch) {
        fingerPressed = false;
        fingerDragging = false;
        return;
    }

    const float scale = getScale(bounds);
    if (!fingerPressed || getPointerState().isPinched() || scale <= 0.0F) {
        return;
    }

    const math::Vec2 middle = center.value_or(natural * 0.5F);
    if (fingerDragging) {
        center = middle - press.motion / scale;
        return;
    }

    const ItemStack::Id panId = context.getId("##pan");
    const bool across = isLargerAcross(bounds) && context.takeDrag(panId, bounds, true);
    const bool along = isLargerDown(bounds) && context.takeDrag(panId, bounds, false);
    if (!across && !along) {
        return;
    }

    fingerDragging = true;
    const ScrollArbiter& arbiter = context.getBackend().getScrollArbiter();
    center = middle - math::Vec2{arbiter.getDragTravel(true), arbiter.getDragTravel(false)} / scale;
}

// The image follows the mouse or the precise pen that holds it by the distance it moved since the last frame.
void ImageView::followDrag(const math::Rect2D& bounds) {
    const std::optional<PointerState::Press>& press = getPointerState().getPress();
    if (!press || !press->isHeld() || press->fingerLike) {
        grabbed.reset();
        return;
    }

    const math::Vec2 moved = press->position - (press->began ? press->start : grabbed.value_or(press->position));
    const float scale = getScale(bounds);
    if (scale > 0.0F && !moved.isZero()) {
        center = center.value_or(natural * 0.5F) - moved / scale;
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
    const int x = static_cast<int>(pixel.x);
    const int y = static_cast<int>(pixel.y);
    // clang-format off
    context.readPixel(image, x, y, [this, &context, x, y](std::optional<math::Color> color, bool delayed) {
        answered = Pointed{.x = x, .y = y, .color = color ? color->toHex() : std::string(), .delayed = delayed};
        context.requestFrame();
    }, getLifetime());
    // clang-format on
}

// The color of a pixel that the CPU answered at once reports in the frame that reached the pixel, and one that the GPU answered later reports in the next frame that draws the view.
void ImageView::reportPixel(Context& context) {
    if (answered) {
        context.emit(*this, *answered);
        answered.reset();
    }
}

// The arrows move the image by a share of the view in their direction.
void ImageView::followKeys(Context& context, const math::Rect2D& bounds, FocusDirection direction) {
    const float scale = getScale(bounds);
    if (scale <= 0.0F) {
        return;
    }

    // An image never mirrors, so the arrows move over it the same way in a right to left interface.
    const math::Vec2 step = bounds.getSize() * kKeyStep / scale;
    math::Vec2 moved = center.value_or(natural * 0.5F);
    if (direction == FocusDirection::Left || direction == FocusDirection::Right) {
        moved.x += direction == FocusDirection::Right ? step.x : -step.x;
    } else {
        moved.y += direction == FocusDirection::Down ? step.y : -step.y;
    }

    center = moved;
    context.playSound(Theme::Sound::Step);
}

void ImageView::zoomAround(const math::Rect2D& bounds, double value, math::Vec2 anchor) {
    const math::Vec2 held = toImage(bounds, anchor);
    zoom = std::clamp(value, 1.0, kMaxZoom);
    placeAt(bounds, held, anchor);
}

void ImageView::placeAt(const math::Rect2D& bounds, math::Vec2 point, math::Vec2 place) {
    const float scale = getScale(bounds);
    if (scale > 0.0F) {
        center = point - (place - bounds.getCenter()) / scale;
    }
}

void ImageView::keepInView(const math::Rect2D& bounds) noexcept {
    const float scale = getScale(bounds);
    if (scale <= 0.0F) {
        return;
    }

    const math::Vec2 middle = natural * 0.5F;
    const math::Vec2 half = bounds.getSize() * 0.5F / scale;
    firstCenter = {std::min(half.x, middle.x), std::min(half.y, middle.y)};
    lastCenter = {std::max(natural.x - half.x, middle.x), std::max(natural.y - half.y, middle.y)};
    const math::Vec2 kept = center.value_or(middle);
    center = {std::clamp(kept.x, firstCenter.x, lastCenter.x), std::clamp(kept.y, firstCenter.y, lastCenter.y)};
}

// A direction past the end of the image goes on to the control around the view, so a gamepad or a remote never stays inside a zoomed image.
bool ImageView::usesFocusDirection(FocusDirection direction) const noexcept {
    if (zoom <= 1.0 || !center) {
        return false;
    }

    switch (direction) {
    case FocusDirection::Left:
        return center->x > firstCenter.x;
    case FocusDirection::Right:
        return center->x < lastCenter.x;
    case FocusDirection::Up:
        return center->y > firstCenter.y;
    case FocusDirection::Down:
        return center->y < lastCenter.y;
    }

    return false;
}

bool ImageView::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Image;
    element.label.assign(context.getText(text));
    Typography::appendNumber(element.value, zoom * 100.0, 0);
    element.value += '%';
    return true;
}

// The image draws clipped to the view over the checkerboard or the background, which an opaque image covers whole and which would show through it where an area around the view fades out, at most as large as `kMaxRaster` pixels for a vector image, and one channel draws as gray through a filter.
void ImageView::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    const math::Rect2D shown = getShown(bounds);
    if (shown.width <= 0.0F || shown.height <= 0.0F) {
        return;
    }

    const math::Rect2D seen = shown.intersection(bounds);
    const float raster = std::min(1.0F, kMaxRaster / std::max(shown.width, shown.height));
    const graphics::Texture texture = context.getImage(image, shown.getSize() * raster);
    painter.pushClip(bounds);
    if (!texture.isOpaque()) {
        paintBehind(painter, bounds.getMin(), seen);
    }

    if (channel == Channel::All) {
        painter.drawImage(texture, shown);
    } else {
        painter.pushFilter(getChannelMatrix());
        painter.drawImage(texture, shown);
        painter.popFilter();
    }

    painter.popClip();
}

void ImageView::paintBehind(Painter& painter, math::Vec2 origin, const math::Rect2D& area) const {
    if (background) {
        painter.drawShape({.bounds = area, .color = *background});
        return;
    }

    paintChecker(painter, origin, area);
}

// The squares keep their place in the view while the image moves under them, and the dark squares of each row sit one square over from those of the row above.
void ImageView::paintChecker(Painter& painter, math::Vec2 origin, const math::Rect2D& area) {
    painter.drawShape({.bounds = area, .color = math::Color::white()});
    const int firstColumn = static_cast<int>((area.x - origin.x) / kCheckerSize);
    const int firstRow = static_cast<int>((area.y - origin.y) / kCheckerSize);
    for (int row = firstRow; origin.y + static_cast<float>(row) * kCheckerSize < area.getBottom(); ++row) {
        for (int column = firstColumn + (firstColumn + row) % 2; origin.x + static_cast<float>(column) * kCheckerSize < area.getRight(); column += 2) {
            const math::Rect2D square{origin.x + static_cast<float>(column) * kCheckerSize, origin.y + static_cast<float>(row) * kCheckerSize, kCheckerSize, kCheckerSize};
            painter.drawShape({.bounds = square.intersection(area), .color = math::Color::fromHex(0xCCCCCCFFU)});
        }
    }
}

// Each row of the matrix gives the red, green, blue and alpha of the result from the red, green, blue and alpha of the image. A color channel keeps the alpha of the image, so what shows through stays, and the alpha shows white as opaque as the image.
graphics2d::Filter2D::ColorMatrix ImageView::getChannelMatrix() const noexcept {
    const std::size_t source = channel == Channel::Red ? 0U : channel == Channel::Green ? 1U : channel == Channel::Blue ? 2U : 3U;
    graphics2d::Filter2D::ColorMatrix matrix;
    matrix.values.fill(0.0F);
    for (std::size_t row = 0; row < 3; ++row) {
        matrix.values[row * 5U + source] = 1.0F;
    }

    matrix.values[3U * 5U + 3U] = 1.0F;
    return matrix;
}

} // namespace haylen::ui
