#include "ui/components/touch/TouchButton.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <utility>

#include "haylen/input/Input.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/EventQueue.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"

namespace haylen::ui {

void TouchButton::describe(KindBuilder<TouchButton>& builder) {
    const Invalidation measured = Invalidation::kLayout | Invalidation::kAccessibility;
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    builder.name("TouchButton").parts({"surface", "label", "image"}).event<Pressed>().event<Released>();
    builder.property<&TouchButton::action>("action", {.invalidation = Invalidation::kNone, .flags = inspected});
    builder.property<&TouchButton::text>("text", {.invalidation = measured});
    builder.property<&TouchButton::image>("image", {.invalidation = measured, .flags = inspected});
    builder.property<&TouchButton::size>("size", {.invalidation = Invalidation::kLayout, .minimum = 8.0, .maximum = 2048.0, .flags = {.inspect = true}});
    builder.property<&TouchButton::touchOnly>("touchOnly", {.invalidation = Invalidation::kNone, .flags = inspected});
    builder.property<&TouchButton::slideIn>("slideIn", {.invalidation = Invalidation::kNone, .flags = inspected});
}

void TouchButton::completeProperties(const PropertyReader& reader) {
    if (action.empty()) {
        reader.fail("action", "names the virtual button to drive and cannot be empty");
    }
}

math::Vec2 TouchButton::measureContent(LayoutContext&, const Constraints&) {
    return {size, size};
}

GestureInterest TouchButton::getGestureInterest(const PointerEvent& pointer) const {
    if (touchOnly && pointer.device != PointerEvent::Device::Touch) {
        return {};
    }

    return {.claim = true, .slideIn = slideIn};
}

void TouchButton::handlePointer(InputContext&, const PointerEvent& event) {
    tracker.follow(event);
}

void TouchButton::render(Context& context, const math::Rect2D&) {
    // A finger that lands on an enabled button belongs to the touch controls, also while the button hides for a mouse, since the finger shows it.
    if (getCommon().enabled) {
        context.addTouchControl(getBounds());
    }

    // A button that shows only to touch paints nothing while the person plays with another device.
    const bool shown = !touchOnly || context.getInput().getLastDevice() == input::InputDevice::Touch;
    if (shown != showing) {
        showing = shown;
        invalidatePaint();
    }

    if (!shown) {
        drawingStopped(context);
        return;
    }

    context.blockPointer(getBounds());

    // A disabled button lets go of what it held and waits for a new press once it is enabled again.
    if (!getCommon().enabled) {
        tracker.reset();
    }

    const bool landed = tracker.takeLanding();
    const bool pressed = getCommon().enabled && (landed || tracker.getPosition().has_value());
    if (pressed) {
        context.holdButton(action);
    }

    // A finger that lands on the button that the frame before showed pressed let go of it first.
    if (pressed && landed && down) {
        context.pressButtonAgain(action);
        context.emit(*this, Released{});
        context.emit(*this, Pressed{});
    }

    if (pressed != down) {
        down = pressed;
        invalidatePaint();
        if (pressed) {
            context.emit(*this, Pressed{});
        } else {
            context.emit(*this, Released{});
        }
    }
}

// The button sinks while it is pressed, so its whole paint follows the press, which changes only when a finger lands or lifts.
void TouchButton::paint(PaintContext& paintContext, Painter& painter) {
    if (!showing) {
        return;
    }

    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    const bool pressed = down;
    const float radius = std::min(bounds.width, bounds.height) * 0.5F;
    const math::Rect2D circle{bounds.getCenter().x - radius, bounds.getCenter().y - radius, radius * 2.0F, radius * 2.0F};
    const math::Color fill = context.getColor(pressed ? Theme::Color::Accent : Theme::Color::Overlay).withAlpha(pressed ? 0.8F : 0.45F);
    Surfaces::draw(painter, context, pressed ? Theme::Surface::TouchButtonPressed : Theme::Surface::TouchButton, circle, fill, context.getColor(Theme::Color::BorderStrong), radius);
    const math::Rect2D content = circle.translated({0.0F, pressed ? 2.0F : 0.0F});
    if (!image.empty()) {
        const float icon = radius;
        painter.drawImage(context.getImage(image, {icon, icon}), {content.getCenter().x - icon * 0.5F, content.getCenter().y - icon * 0.5F, icon, icon});
    }

    if (const std::string_view shown = context.getText(text); !shown.empty()) {
        paintLabel(painter, context, content, shown);
    }
}

// The label keeps a margin inside the ring along the chord at the top and bottom of its line, and a label wider than that draws smaller, down to half its size, and ends with an ellipsis when it still does not fit.
void TouchButton::paintLabel(Painter& painter, Context& context, const math::Rect2D& circle, std::string_view shown) {
    const float radius = circle.width * 0.5F;
    const float lineHeight = Typography::getLineHeight(context, Theme::Font::Button);
    const float half = std::min(lineHeight * 0.5F, radius);
    const float room = std::max(0.0F, 2.0F * std::sqrt(radius * radius - half * half) - context.getMetric(Theme::Metric::ContentSpacing) * 2.0F);
    const float natural = Typography::measure(context, Theme::Font::Button, shown).x;
    const float scale = natural > room ? std::max(kMinLabelScale, room / natural) : 1.0F;
    const std::string_view fitted = natural * scale > room ? Typography::elide(context, Theme::Font::Button, shown, room / scale) : shown;
    const float height = lineHeight * scale;
    const math::Rect2D line{circle.x, LayoutContext::alignTo(Alignment::Center, circle.y, circle.height, height, context.getBackend().getDensity().y), circle.width, height};
    Typography::drawParagraph(painter, context, Theme::Font::Button, line, context.getColor(Theme::Color::OnAccent), fitted, Alignment::Center, {}, scale);
}

// A finger that the button before this one already reported holds this one down without a second report, and one that lifted since then releases it.
void TouchButton::pressKept(const PointerState::Press& press) {
    tracker.resume(press);
    down = !press.began;
}

void TouchButton::pressLost(EventQueue& found) {
    if (std::exchange(down, false)) {
        found.push(getId(), Released{});
    }
}

void TouchButton::drawingStopped(Context& context) {
    tracker.reset();

    if (std::exchange(down, false)) {
        context.emit(*this, Released{});
    }
}

bool TouchButton::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Button;
    element.label.assign(context.getText(text));
    element.actions = platform::AccessibilityElement::Activate;
    return true;
}

} // namespace haylen::ui
