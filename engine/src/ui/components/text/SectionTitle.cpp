#include "ui/components/text/SectionTitle.hpp"

#include <string_view>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void SectionTitle::describe(KindBuilder<SectionTitle>& builder) {
    builder.name("SectionTitle");
    builder.property<&SectionTitle::text>("text", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility});
}

math::Vec2 SectionTitle::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const std::string_view title = context.getText(text);
    const float availableWidth = constraints.getAvailableWidth();
    const math::Vec2 size = Typography::measureParagraph(context, Theme::Font::Heading, title, availableWidth);
    reportBaseline(Widgets::getParagraphBaseline(context, Theme::Font::Heading, title, availableWidth));
    return {size.x, size.y + context.getMetric(Theme::Metric::ItemSpacing) * 0.5F};
}

void SectionTitle::render(Context&, const math::Rect2D&) {}

void SectionTitle::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    Typography::drawParagraph(painter, context, Theme::Font::Heading, bounds, context.getColor(Theme::Color::Text), context.getText(text), Alignment::Start);
}

bool SectionTitle::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Heading;
    element.label.assign(context.getText(text));
    return true;
}

} // namespace haylen::ui
