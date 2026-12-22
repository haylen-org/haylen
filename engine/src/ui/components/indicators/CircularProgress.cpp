#include "ui/components/indicators/CircularProgress.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <string_view>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"

namespace haylen::ui {

void CircularProgress::describe(KindBuilder<CircularProgress>& builder) {
    const Invalidation measured = Invalidation::kLayout | Invalidation::kAccessibility;
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    const core::TypeDescriptor::Flags animated{.animate = true, .inspect = true};
    builder.name("CircularProgress").parts({"track", "fill", "image", "label"});
    builder.property<&CircularProgress::value>("value", {.invalidation = measured, .minimum = 0.0, .maximum = 1.0, .flags = animated});
    builder.property<&CircularProgress::size>("size", {.invalidation = Invalidation::kLayout, .minimum = 0.0, .maximum = 2048.0, .flags = {.inspect = true}});
    builder.property<&CircularProgress::thickness>("thickness", {.invalidation = Invalidation::kLayout, .minimum = 0.0, .maximum = 512.0, .flags = animated});
    builder.choice<&CircularProgress::tone>("tone", {.invalidation = Invalidation::kPaint, .flags = inspected});
    builder.property<&CircularProgress::text>("text", {.invalidation = measured});
    builder.property<&CircularProgress::image>("image", {.invalidation = measured, .flags = inspected});
}

// The circle grows past its side to hold its text inside the ring, so a larger text size of the system never cuts the text in the middle.
math::Vec2 CircularProgress::measureContent(LayoutContext& layout, const Constraints&) {
    Context& context = layout.getContext();
    const float side = getSide(context);
    const std::string_view shown = context.getText(text);
    if (shown.empty()) {
        return {side, side};
    }

    const math::Vec2 label = Typography::measure(context, getFont(side), shown);
    const float inset = getVariant() != "cooldown" ? getThickness(context) : 0.0F;
    const float holding = 2.0F * (std::hypot(label.x * 0.5F, label.y * 0.5F) + inset);
    const float grown = std::max(side, holding);
    return {grown, grown};
}

float CircularProgress::getSide(Context& context) const {
    return size > 0.0F ? size : context.getMetric(Theme::Metric::CircularProgressSize);
}

float CircularProgress::getThickness(Context& context) const {
    return thickness > 0.0F ? thickness : context.getMetric(Theme::Metric::CircularProgressThickness);
}

Theme::Font CircularProgress::getFont(float side) noexcept {
    return side < 80.0F ? Theme::Font::Caption : Theme::Font::Body;
}

void CircularProgress::render(Context&, const math::Rect2D&) {}

void CircularProgress::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    const float radius = std::min(bounds.width, bounds.height) * 0.5F;
    const math::Vec2 center = bounds.getCenter();
    const bool ring = getVariant() != "cooldown";
    if (ring) {
        paintRing(painter, context, center, radius);
    } else {
        paintCooldown(painter, context, center, radius);
    }

    const std::string_view shown = context.getText(text);
    if (shown.empty()) {
        return;
    }

    const Theme::Font font = getFont(getSide(context));
    const float line = Typography::getLineHeight(context, font);
    const math::Rect2D label{center.x - radius, center.y - line * 0.5F, radius * 2.0F, line};
    if (ring) {
        Typography::drawAligned(painter, context, font, label, context.getColor(Theme::Color::Text), shown, Alignment::Center);
    } else {
        Typography::drawParagraph(painter, context, font, label, context.getColor(Theme::Color::Text), shown, Alignment::Center, {.outline = context.getColor(Theme::Color::Window)});
    }
}

// The track and the fill are bands along the edge of the circle, the fill cut to the share of the value.
void CircularProgress::paintRing(Painter& painter, Context& context, math::Vec2 center, float radius) const {
    const float width = getThickness(context);
    const math::Rect2D circle = math::Rect2D::fromCenter(center, {radius * 2.0F, radius * 2.0F});
    const std::array<float, 4> round{radius, radius, radius, radius};
    painter.drawShape({.bounds = circle, .radii = round, .color = math::Color::transparent(), .borderWidth = width, .borderColor = context.getColor(Theme::Color::Border)});

    if (value <= 0.0F) {
        return;
    }

    // The fill starts at the top and runs clockwise, which is the direction screen angles grow in.
    constexpr float kTop = -std::numbers::pi_v<float> * 0.5F;
    const Widgets::Tone fillTone = tone == Widgets::Tone::Neutral ? Widgets::Tone::Accent : tone;
    painter.drawShape({.bounds = circle, .radii = round, .startAngle = kTop, .sweep = std::numbers::pi_v<float> * 2.0F * value, .color = math::Color::transparent(), .borderWidth = width, .borderColor = context.getColor(Widgets::getToneColors(fillTone).fill)});
}

void CircularProgress::paintCooldown(Painter& painter, Context& context, math::Vec2 center, float radius) const {
    const math::Rect2D square{center.x - radius, center.y - radius, radius * 2.0F, radius * 2.0F};
    if (!image.empty()) {
        painter.drawImage(context.getImage(image, square.getSize()), square);
    } else {
        Surfaces::draw(painter, context, Theme::Surface::Badge, square, context.getColor(Widgets::getToneColors(tone).background), std::nullopt, radius);
    }

    if (value <= 0.0F) {
        return;
    }

    // The shade covers the sector of the circle still waiting and uncovers the picture clockwise from the top as the value falls.
    constexpr float kTwoPi = std::numbers::pi_v<float> * 2.0F;
    const float start = -std::numbers::pi_v<float> * 0.5F + kTwoPi * (1.0F - value);
    painter.drawShape({.bounds = square, .radii = {radius, radius, radius, radius}, .startAngle = start, .sweep = kTwoPi * value, .color = context.getColor(Theme::Color::Overlay)});
}

bool CircularProgress::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::ProgressBar;
    element.label.assign(context.getText(text));
    Typography::appendNumber(element.value, static_cast<double>(value) * 100.0, 0);
    element.value.push_back('%');
    return true;
}

} // namespace haylen::ui
