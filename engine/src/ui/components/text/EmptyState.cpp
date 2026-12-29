#include "ui/components/text/EmptyState.hpp"

#include <algorithm>
#include <string>

#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"

namespace haylen::ui {

void EmptyState::describe(KindBuilder<EmptyState>& builder) {
    const Invalidation measured = Invalidation::kLayout | Invalidation::kAccessibility;
    builder.name("EmptyState").parts({"image", "title", "message"});
    builder.property<&EmptyState::image>("image", {.invalidation = measured, .flags = {.inspect = true}});
    builder.property<&EmptyState::title>("title", {.invalidation = measured});
    builder.property<&EmptyState::message>("message", {.invalidation = measured});
    builder.property<&EmptyState::imageSize>("imageSize", {.invalidation = Invalidation::kLayout, .minimum = 0.0, .maximum = 4096.0, .flags = {.animate = true, .inspect = true}});
}

// The picture, the title and the message stack in that order, and a part that is empty takes no room and no gap. The lines of text wrap at the reading width of the theme, so a long message never runs across a whole screen.
math::Vec2 EmptyState::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const float availableWidth = constraints.getAvailableWidth();
    const float spacing = context.getMetric(Theme::Metric::ItemSpacing);
    const float lines = std::min(availableWidth, context.getMetric(Theme::Metric::ReadingWidth));
    const std::string_view titleText = context.getText(title);
    const std::string_view messageText = context.getText(message);
    math::Vec2 size = image.empty() ? math::Vec2{} : math::Vec2{imageSize, imageSize};
    float gap = image.empty() ? 0.0F : spacing;
    if (!titleText.empty()) {
        const math::Vec2 measured = Typography::measureParagraph(context, Theme::Font::Heading, titleText, lines);
        size = {std::max(size.x, measured.x), size.y + gap + measured.y};
        gap = spacing * 0.5F;
    }

    if (!messageText.empty()) {
        const math::Vec2 measured = Typography::measureParagraph(context, Theme::Font::Body, messageText, lines);
        size = {std::max(size.x, measured.x), size.y + gap + measured.y};
    }

    return size;
}

void EmptyState::render(Context&, const math::Rect2D&) {}

void EmptyState::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    const float spacing = context.getMetric(Theme::Metric::ItemSpacing);
    const float width = std::min(bounds.width, context.getMetric(Theme::Metric::ReadingWidth));
    const float density = context.getBackend().getDensity().x;
    const math::Rect2D column{LayoutContext::alignTo(Alignment::Center, bounds.x, bounds.width, width, density), bounds.y, width, bounds.height};
    float y = bounds.y;
    float gap = 0.0F;
    if (!image.empty()) {
        painter.drawImage(context.getImage(image, {imageSize, imageSize}), {LayoutContext::alignTo(Alignment::Center, bounds.x, bounds.width, imageSize, density), y, imageSize, imageSize});
        y += imageSize;
        gap = spacing;
    }

    if (const std::string_view titleText = context.getText(title); !titleText.empty()) {
        y += gap;
        const float titleHeight = Typography::measureParagraph(context, Theme::Font::Heading, titleText, column.width).y;
        Typography::drawParagraph(painter, context, Theme::Font::Heading, {column.x, y, column.width, titleHeight}, context.getColor(Theme::Color::Text), titleText, Alignment::Center);
        y += titleHeight;
        gap = spacing * 0.5F;
    }

    if (const std::string_view messageText = context.getText(message); !messageText.empty()) {
        y += gap;
        Typography::drawParagraph(painter, context, Theme::Font::Body, {column.x, y, column.width, bounds.getBottom() - y}, context.getColor(Theme::Color::TextMuted), messageText, Alignment::Center);
    }
}

bool EmptyState::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Text;
    AccessibilityTree::appendParts(element.label, {context.getText(title), context.getText(message)});
    return true;
}

} // namespace haylen::ui
