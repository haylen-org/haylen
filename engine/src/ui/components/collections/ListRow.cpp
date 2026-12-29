#include "ui/components/collections/ListRow.hpp"

#include <algorithm>
#include <string>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"
#include "ui/components/ChoiceItem.hpp"

namespace haylen::ui {

Widgets::Interaction ListRow::interact(Context& context, const math::Rect2D& bounds, float radius) {
    const float rounding = radius < 0.0F ? context.getMetric(Theme::Metric::ControlRadius) * 0.5F : radius;
    return Widgets::interact(context, bounds, rounding, "##row");
}

std::array<float, 4> ListRow::getRadii(Context& context, const math::Rect2D& bounds, float radius) {
    if (radius >= 0.0F) {
        return Surfaces::getRadii(radius);
    }

    return context.getInnerRadii(bounds, context.getMetric(Theme::Metric::ControlRadius) * 0.5F);
}

void ListRow::paintHighlight(Painter& painter, Context& context, const math::Rect2D& bounds, const InteractionState& state, bool selected, const std::array<float, 4>& radii) {
    const bool pressed = state.has(InteractionState::State::Pressed);
    if (!selected && !pressed && !state.has(InteractionState::State::Hovered)) {
        return;
    }

    Theme::Surface surface = pressed ? Theme::Surface::CellPressed : Theme::Surface::CellHover;
    Theme::Color color = pressed ? Theme::Color::Pressed : Theme::Color::Hover;
    if (selected) {
        surface = Theme::Surface::CellSelected;
        color = Theme::Color::Selection;
    }

    Surfaces::draw(painter, context, surface, bounds, context.getColor(color), std::nullopt, radii);
}

// The image stands on the side the UI starts, before the text, and takes the color of the text unless the item sets its icon color.
void ListRow::paintContent(Painter& painter, Context& context, const math::Rect2D& bounds, const ChoiceItem& item) {
    float x = bounds.x + context.getMetric(Theme::Metric::RowPadding);
    if (!item.image.empty()) {
        const float icon = context.getMetric(Theme::Metric::IconSize);
        painter.drawImage(context.getImage(item.image, {icon, icon}), context.mirror({x, Widgets::centerAcross(context, bounds, icon), icon, icon}, bounds), item.iconColor.resolve(context, context.getColor(Theme::Color::Text)));
        x += icon + context.getMetric(Theme::Metric::RowPadding);
    }

    const math::Rect2D text = context.mirror(math::Rect2D::fromMinMax({x, bounds.y}, {bounds.getRight() - context.getMetric(Theme::Metric::RowPadding), bounds.getBottom()}), bounds);
    const std::string_view caption = context.getText(item.caption);
    if (caption.empty()) {
        Typography::drawAligned(painter, context, Theme::Font::Body, text, context.getColor(Theme::Color::Text), context.getText(item.text), Alignment::Start);
        return;
    }

    const float body = Typography::getLineHeight(context, Theme::Font::Body);
    const float small = Typography::getLineHeight(context, Theme::Font::Caption);
    const float top = bounds.getCenter().y - (body + small) * 0.5F;
    Typography::drawAligned(painter, context, Theme::Font::Body, {text.x, top, text.width, body}, context.getColor(Theme::Color::Text), context.getText(item.text), Alignment::Start);
    Typography::drawAligned(painter, context, Theme::Font::Caption, {text.x, top + body, text.width, small}, context.getColor(Theme::Color::TextMuted), caption, Alignment::Start);
}

float ListRow::getHeight(Context& context, bool captioned) {
    return context.getMetric(Theme::Metric::ListRowHeight) + (captioned ? context.getLineGrowth(Theme::Font::Caption) : 0.0F);
}

float ListRow::measure(Context& context, const ChoiceItem& item) {
    const float image = item.image.empty() ? 0.0F : context.getMetric(Theme::Metric::IconSize) + context.getMetric(Theme::Metric::RowPadding);
    const float text = std::max(Typography::measure(context, Theme::Font::Body, context.getText(item.text)).x, Typography::measure(context, Theme::Font::Caption, context.getText(item.caption)).x);
    return image + text + context.getMetric(Theme::Metric::RowPadding) * 2.0F;
}

} // namespace haylen::ui
