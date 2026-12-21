#include "ui/components/text/PageHeader.hpp"

#include <algorithm>
#include <string>
#include <string_view>

#include "haylen/math/Insets.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void PageHeader::describe(KindBuilder<PageHeader>& builder) {
    const Invalidation measured = Invalidation::kLayout | Invalidation::kAccessibility;
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    builder.name("PageHeader").parts({"surface", "title", "caption"});
    builder.property<&PageHeader::title>("title", {.invalidation = measured});
    builder.property<&PageHeader::caption>("caption", {.invalidation = measured});
    builder.property<&PageHeader::banner>("banner", {.invalidation = measured, .flags = inspected});
    builder.choiceOf<Typography::kAlignments, &PageHeader::textAlign>("textAlign", {.invalidation = Invalidation::kPaint, .flags = inspected});
}

// The header reports the baseline of the first line of its title, which draws from the top of its padding.
math::Vec2 PageHeader::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const math::Insets padding = getInsets(context);
    const float width = std::max(0.0F, constraints.getAvailableWidth() - padding.getHorizontal());
    const std::string_view titleText = context.getText(title);
    math::Vec2 size = Typography::measureParagraph(context, Theme::Font::Title, titleText, width);
    reportBaseline(padding.top + Widgets::getParagraphBaseline(context, Theme::Font::Title, titleText, width));
    if (const std::string_view captionText = context.getText(caption); !captionText.empty()) {
        const math::Vec2 captionSize = Typography::measureParagraph(context, Theme::Font::Body, captionText, width);
        size = {std::max(size.x, captionSize.x), size.y + captionSize.y + context.getMetric(Theme::Metric::ItemSpacing) * 0.25F};
    }

    return {size.x + padding.getHorizontal(), size.y + padding.getVertical()};
}

void PageHeader::render(Context&, const math::Rect2D&) {}

void PageHeader::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    if (banner) {
        Surfaces::draw(painter, context, Theme::Surface::Banner, bounds, context.getColor(Theme::Color::Accent), std::nullopt);
    }

    const math::Rect2D inner = bounds.inset(getInsets(context));
    const std::string_view titleText = context.getText(title);
    const float titleHeight = Typography::measureParagraph(context, Theme::Font::Title, titleText, inner.width).y;
    Typography::drawParagraph(painter, context, Theme::Font::Title, {inner.x, inner.y, inner.width, titleHeight}, context.getColor(banner ? Theme::Color::OnAccent : Theme::Color::Text), titleText, textAlign);

    if (const std::string_view captionText = context.getText(caption); !captionText.empty()) {
        const float top = inner.y + titleHeight + context.getMetric(Theme::Metric::ItemSpacing) * 0.25F;
        Typography::drawParagraph(painter, context, Theme::Font::Body, {inner.x, top, inner.width, inner.getBottom() - top}, context.getColor(banner ? Theme::Color::OnAccent : Theme::Color::TextMuted), captionText, textAlign);
    }
}

math::Insets PageHeader::getInsets(Context& context) const {
    if (!banner) {
        return {};
    }

    const math::Insets image = Surfaces::getPadding(context, Theme::Surface::Banner);
    const float x = context.getMetric(Theme::Metric::PanelPadding);
    const float y = context.getMetric(Theme::Metric::ControlPaddingY);
    return {image.left + x, image.top + y, image.right + x, image.bottom + y};
}

bool PageHeader::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Heading;
    AccessibilityTree::appendParts(element.label, {context.getText(title), context.getText(caption)});
    return true;
}

} // namespace haylen::ui
