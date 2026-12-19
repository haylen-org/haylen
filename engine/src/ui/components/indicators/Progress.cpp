#include "ui/components/indicators/Progress.hpp"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "haylen/ui/style/BoxStyle.hpp"
#include "haylen/ui/style/ComponentStyle.hpp"
#include "haylen/ui/style/Corners.hpp"
#include "haylen/ui/style/Paint.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void Progress::describe(KindBuilder<Progress>& builder) {
    const Invalidation measured = Invalidation::kLayout | Invalidation::kAccessibility;
    builder.name("Progress").parts({"track", "fill", "label"});
    builder.property<&Progress::value>("value", {.invalidation = measured, .minimum = 0.0, .maximum = 1.0, .flags = {.animate = true, .inspect = true}});
    builder.choice<Widgets::kTones, &Progress::tone>("tone", {.invalidation = Invalidation::kStyle, .flags = {.inspect = true}});
    builder.property<&Progress::text>("text", {.invalidation = measured});
}

math::Vec2 Progress::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const float availableWidth = constraints.getAvailableWidth();
    return {std::min(availableWidth, 320.0F), std::max(context.getMetric(Theme::Metric::ProgressHeight), text.isEmpty() ? 0.0F : Typography::getLineHeight(context, Theme::Font::Caption) + 8.0F)};
}

// The label draws twice, cut where the fill ends across the bar: in the ink of the tone over the fill and in the text color over the empty track, so every letter keeps its contrast. The fill grows from the side the UI starts.
void Progress::render(Context&, const math::Rect&) {}

void Progress::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect& bounds = paintContext.getContent();
    const math::Rect filled = Widgets::paintProgress(painter, context, bounds, value, getPartStyle("track"), getPartStyle("fill"));
    const std::string_view shown = context.getText(text);
    if (shown.empty()) {
        return;
    }

    const float lineHeight = Typography::getLineHeight(context, Theme::Font::Caption);
    const math::Rect line{bounds.x, bounds.getCenter().y - lineHeight * 0.5F, bounds.width, lineHeight};
    // The text changes color at the edge of the fill, which an empty bar has where it starts filling.
    const bool rightToLeft = context.isRightToLeft();
    float edge = rightToLeft ? filled.x : filled.getRight();
    if (filled.isEmpty()) {
        edge = rightToLeft ? bounds.getRight() : bounds.x;
    }

    const math::Rect start = math::Rect::fromMinMax(bounds.getMin(), {edge, bounds.getBottom()});
    const math::Rect end = math::Rect::fromMinMax({edge, bounds.y}, bounds.getMax());
    const math::Color ink = context.getColor(Widgets::getToneColors(tone == Widgets::Tone::Neutral ? Widgets::Tone::Accent : tone).ink);
    const math::Color plain = context.getColor(Theme::Color::Text);

    for (const auto& [part, color] : {std::pair{start, rightToLeft ? plain : ink}, std::pair{end, rightToLeft ? ink : plain}}) {
        if (part.width <= 0.0F) {
            continue;
        }

        painter.pushClip(part);
        Typography::drawParagraph(painter, context, Theme::Font::Caption, line, color, shown, Alignment::Center);
        painter.popClip();
    }
}

bool Progress::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::ProgressBar;
    element.label.assign(context.getText(text));
    Typography::appendNumber(element.value, static_cast<double>(value) * 100.0, 0);
    element.value.push_back('%');
    return true;
}

// The track and the fill round their ends into half circles, and the fill takes the color of the tone, where a neutral bar fills with the accent.
void Progress::writeDefaultStyle(Context& context, ComponentStyle& style) const {
    Component::writeDefaultStyle(context, style);
    const Theme::Color fill = Widgets::getToneColors(tone == Widgets::Tone::Neutral ? Widgets::Tone::Accent : tone).fill;

    BoxStyle& trackBox = style.getPart("track").getBase().box;
    trackBox.background = std::vector<Paint>{Paint(Theme::Color::Border), Paint(Theme::Surface::Track)};
    trackBox.radius = Corners::all(Corners::kPill);

    BoxStyle& fillBox = style.getPart("fill").getBase().box;
    fillBox.background = std::vector<Paint>{Paint(fill), Paint(Theme::Surface::TrackFill)};
    fillBox.radius = Corners::all(Corners::kPill);
}

} // namespace haylen::ui
