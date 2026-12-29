#include "ui/components/buttons/ImageButton.hpp"

#include <string>
#include <string_view>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void ImageButton::describe(KindBuilder<ImageButton>& builder) {
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    const core::TypeDescriptor::Flags animated{.animate = true, .inspect = true};
    builder.name("ImageButton").parts({"image", "label"}).event<Clicked>();
    builder.property<&ImageButton::image>("image", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility, .flags = inspected});
    builder.property<&ImageButton::hoverImage>("hoverImage", {.invalidation = Invalidation::kPaint, .flags = inspected});
    builder.property<&ImageButton::pressedImage>("pressedImage", {.invalidation = Invalidation::kPaint, .flags = inspected});
    builder.property<&ImageButton::text>("text", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility});
    builder.property<&ImageButton::scale>("scale", {.invalidation = Invalidation::kLayout, .minimum = 0.0, .maximum = 64.0, .flags = animated});
    builder.property<&ImageButton::tint>("tint", {.invalidation = Invalidation::kPaint, .flags = animated});
}

// The text draws on one line centered over the picture.
math::Vec2 ImageButton::measureContent(LayoutContext& layout, const Constraints&) {
    Context& context = layout.getContext();
    const math::Vec2 natural = context.getImageSize(image);
    const math::Vec2 size = natural.x > 0.0F && natural.y > 0.0F ? natural * scale : math::Vec2{context.getMetric(Theme::Metric::ControlHeight), context.getMetric(Theme::Metric::ControlHeight)};
    if (const std::string_view label = context.getText(text); !label.empty()) {
        reportBaseline(Widgets::getAlignedBaseline(context, Theme::Font::Button, size.y));
    }

    return size;
}

void ImageButton::render(Context& context, const math::Rect2D&) {
    const Widgets::Interaction state = Widgets::interact(context, getBounds(), context.getMetric(Theme::Metric::ControlRadius));

    if (takeFocusRequest()) {
        Widgets::focusItem(context, state.id, state.bounds);
    }

    if (state.clicked) {
        context.playSound(Theme::Sound::Press);
        context.emit(*this, Clicked{.clicks = state.clicks});
    }
}

// The image and the label over it follow the pointer and the presses, which pick the image, shade it and push it down, so the whole button paints as its highlight.
void ImageButton::paintHighlight(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const InteractionState& state = getInteraction();
    const bool hovering = state.has(InteractionState::State::Hovered);
    const bool held = state.has(InteractionState::State::Pressed);
    const std::string& releasedImage = hovering && !hoverImage.empty() ? hoverImage : image;
    const std::string& path = held && !pressedImage.empty() ? pressedImage : releasedImage;
    const bool dimmed = hovering && hoverImage.empty() && !(held && !pressedImage.empty());
    const math::Color shade = dimmed ? math::Color{tint.r * 0.9F, tint.g * 0.9F, tint.b * 0.9F, tint.a} : tint;
    const float pressed = held && pressedImage.empty() ? 2.0F : 0.0F;
    const math::Rect2D area = paintContext.getBounds().translated({0.0F, pressed});
    painter.drawImage(context.getImage(path, area.getSize()), area, shade);

    if (const std::string_view shown = context.getText(text); !shown.empty()) {
        Typography::drawAligned(painter, context, Theme::Font::Button, paintContext.getContent().translated({0.0F, pressed}), context.getColor(Theme::Color::OnAccent), shown, Alignment::Center);
    }
}

bool ImageButton::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Button;
    element.label.assign(context.getText(text));
    element.actions = platform::AccessibilityElement::Activate;
    return true;
}

} // namespace haylen::ui
