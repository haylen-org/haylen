#include "ui/components/PopupField.hpp"

#include <imgui.h>

#include "haylen/math/Insets.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Popup.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

// The field keeps half its height for the chevron beside the padding of its text, and its text draws on one line centered inside the padding of the field.
PopupField::Measure PopupField::measure(Context& context, float textWidth) {
    const float height = context.getMetric(Theme::Metric::ControlHeight);
    const math::Insets padding = Surfaces::getPadding(context, Theme::Surface::Field);
    const float baseline = padding.top + Widgets::getAlignedBaseline(context, Theme::Font::Body, height - padding.getVertical());
    return {.size = {textWidth + context.getMetric(Theme::Metric::ControlPaddingX) * 2.0F + height * 0.5F, height}, .baseline = baseline};
}

void PopupField::open(Context& context, Popup& popup) {
    context.playSound(Theme::Sound::Press);
    popup.open(context);
}

bool PopupField::follow(Context& context, const Popup& popup) {
    const bool open = popup.isOpen(context);
    if (open == opened) {
        return false;
    }

    opened = open;
    return true;
}

void PopupField::paint(Painter& painter, Context& context, const math::Rect2D& content, std::string_view shown, bool empty) {
    const float padding = context.getMetric(Theme::Metric::ControlPaddingX) * 0.5F;
    const float chevron = content.height * 0.5F;
    const math::Rect2D inner = content.inset(Surfaces::getPadding(context, Theme::Surface::Field));
    const math::Rect2D label = context.mirror({inner.x + padding, inner.y, inner.width - padding * 2.0F - chevron, inner.height}, inner);
    Typography::drawAligned(painter, context, Theme::Font::Body, label, context.getColor(empty ? Theme::Color::TextMuted : Theme::Color::Text), shown, Alignment::Start);
    const math::Vec2 center = context.mirror({inner.getRight() - padding - chevron, inner.y, chevron, inner.height}, inner).getCenter();
    Widgets::arrow(painter, context, center, chevron * 0.5F, ImGuiDir_Down, context.getColor(Theme::Color::TextMuted));
}

void PopupField::paintHighlight(Painter& painter, Context& context, const math::Rect2D& bounds, bool hovering) const {
    const Theme::Surface surface = opened ? Theme::Surface::FieldFocused : Theme::Surface::Field;
    Surfaces::draw(painter, context, surface, bounds, context.getColor(hovering ? Theme::Color::BorderStrong : Theme::Color::Raised), context.getColor(opened ? Theme::Color::Focus : Theme::Color::Border));
}

} // namespace haylen::ui
