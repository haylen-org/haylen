#include "ui/components/touch/TouchStick.hpp"

#include <algorithm>
#include <optional>

#include "haylen/input/Input.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"

namespace haylen::ui {

void TouchStick::describe(KindBuilder<TouchStick>& builder) {
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    const core::TypeDescriptor::Flags animated{.animate = true, .inspect = true};
    builder.name("TouchStick").parts({"base", "knob"});
    builder.property<&TouchStick::action>("action", {.invalidation = Invalidation::kNone, .flags = inspected});
    builder.property<&TouchStick::radius>("radius", {.invalidation = Invalidation::kPaint, .minimum = 8.0, .maximum = 2048.0, .flags = animated});
    builder.property<&TouchStick::deadZone>("deadZone", {.invalidation = Invalidation::kNone, .minimum = 0.0, .maximum = 0.95, .flags = animated});
    builder.choice<&TouchStick::mode>("mode", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.property<&TouchStick::touchOnly>("touchOnly", {.invalidation = Invalidation::kNone, .flags = inspected});
}

void TouchStick::completeProperties(const PropertyReader& reader) {
    if (action.empty()) {
        reader.fail("action", "names the virtual stick to drive and cannot be empty");
    }
}

math::Vec2 TouchStick::measureContent(LayoutContext&, const Constraints&) {
    return {radius * 2.0F, radius * 2.0F};
}

GestureInterest TouchStick::getGestureInterest(const PointerEvent& down) const {
    if (touchOnly && down.device != PointerEvent::Device::Touch) {
        return {};
    }

    return {.claim = true};
}

void TouchStick::handlePointer(InputContext&, const PointerEvent& event) {
    tracker.follow(event);
}

void TouchStick::render(Context& context, const math::Rect2D& bounds) {
    // A finger that lands on an enabled stick belongs to the touch controls, also while the stick hides for a mouse, since the finger shows it.
    if (getCommon().enabled) {
        context.addTouchControl(getBounds());
    }

    if (touchOnly && context.getInput().getLastDevice() != input::InputDevice::Touch) {
        drawingStopped(context);
        show(Pose{});
        return;
    }

    context.blockPointer(getBounds());

    // A disabled stick rests at the center and waits for a new press once it is enabled again.
    if (!getCommon().enabled) {
        tracker.reset();
    }

    const std::optional<math::Vec2> pointer = getCommon().enabled ? tracker.getPosition() : std::nullopt;
    if (!pointer) {
        held.reset();
    }

    const math::Vec2 center = pointer ? placeCenter(bounds, *pointer) : bounds.getCenter();
    math::Vec2 value;
    if (pointer) {
        const math::Vec2 offset = ((*pointer - center) / radius).clampedLength(1.0F);
        const float length = offset.getLength();
        value = length <= deadZone ? math::Vec2{} : offset * ((length - deadZone) / (1.0F - deadZone) / length);
    }

    context.setStick(action, value);

    const math::Vec2 drawOffset = getBounds().getMin() - getLayoutBounds().getMin();
    const float knob = radius * kKnobScale;
    const math::Vec2 knobCenter = center + value.clampedLength(1.0F) * (radius - knob);
    show({.center = center - drawOffset, .knob = knobCenter - drawOffset, .pressed = pointer.has_value(), .showing = true});
}

// The ring and the knob follow the finger, so they record as the highlight of the stick each frame that the pose changes.
void TouchStick::show(const Pose& value) {
    if (value == pose) {
        return;
    }

    pose = value;
    invalidateHighlight();
}

void TouchStick::paintHighlight(PaintContext& paintContext, Painter& painter) {
    if (!pose.showing) {
        return;
    }

    Context& context = paintContext.getContext();
    paintBase(painter, context, pose.center, pose.pressed);
    paintKnob(painter, context, pose.knob, radius * kKnobScale, pose.pressed);
}

// A theme without a picture of the base draws it as a ring with a guide ring where the knob turns, so the stick reads as a control and not a disc.
void TouchStick::paintBase(Painter& painter, Context& context, math::Vec2 center, bool pressed) const {
    const math::Rect2D ring{center.x - radius, center.y - radius, radius * 2.0F, radius * 2.0F};
    const math::Color base = context.getColor(Theme::Color::Overlay);
    if (context.getSurface(Theme::Surface::StickBase) != nullptr) {
        Surfaces::draw(painter, context, Theme::Surface::StickBase, ring, base.withAlpha(pressed ? 0.45F : 0.3F), context.getColor(Theme::Color::BorderStrong), radius);
        return;
    }

    const float border = context.getMetric(Theme::Metric::BorderWidth);
    painter.drawShape({.bounds = ring, .radii = {radius, radius, radius, radius}, .color = base.withAlpha(pressed ? 0.5F : 0.35F), .borderWidth = border * 1.5F, .borderColor = context.getColor(pressed ? Theme::Color::Accent : Theme::Color::BorderStrong)});
    const float guide = radius * 0.55F;
    Surfaces::outline(painter, math::Rect2D::fromCenter(center, {guide * 2.0F, guide * 2.0F}), context.getColor(Theme::Color::BorderStrong).withAlpha(0.6F), guide, border);
}

// A theme without a picture of the knob draws it raised over a soft shadow, with a rim in the accent color.
void TouchStick::paintKnob(Painter& painter, Context& context, math::Vec2 center, float knob, bool pressed) const {
    const math::Rect2D area{center.x - knob, center.y - knob, knob * 2.0F, knob * 2.0F};
    const math::Color fill = context.getColor(Theme::Color::OnAccent).withAlpha(pressed ? 0.95F : 0.8F);
    if (context.getSurface(Theme::Surface::StickKnob) != nullptr) {
        Surfaces::draw(painter, context, Theme::Surface::StickKnob, area, fill, std::nullopt, knob);
        return;
    }

    painter.drawShape({.bounds = area.translated({0.0F, knob * 0.12F}), .radii = {knob, knob, knob, knob}, .color = context.getColor(Theme::Color::Shadow), .softness = knob * 0.3F});
    painter.drawShape({.bounds = area, .radii = {knob, knob, knob, knob}, .color = fill, .borderWidth = context.getMetric(Theme::Metric::BorderWidth) * 2.0F, .borderColor = context.getColor(Theme::Color::Accent)});
}

// The ring of a floating or following stick starts where the finger lands, and a following ring moves after a finger that leaves it, staying inside the area of the stick.
math::Vec2 TouchStick::placeCenter(const math::Rect2D& bounds, math::Vec2 pointer) {
    if (mode == Mode::Fixed) {
        return bounds.getCenter();
    }

    math::Vec2 center = held.value_or(tracker.getStart());
    const math::Vec2 offset = pointer - center;
    const float length = offset.getLength();
    if (mode == Mode::Following && length > radius) {
        center = pointer - offset * (radius / length);
        center = {std::clamp(center.x, bounds.x, bounds.getRight()), std::clamp(center.y, bounds.y, bounds.getBottom())};
    }

    held = center;
    return center;
}

void TouchStick::pressKept(const PointerState::Press& press) {
    tracker.resume(press);
}

void TouchStick::drawingStopped(Context&) {
    tracker.reset();
    held.reset();
}

} // namespace haylen::ui
