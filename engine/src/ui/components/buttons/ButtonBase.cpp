#include "ui/components/buttons/ButtonBase.hpp"

#include <optional>
#include <string_view>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void ButtonBase::readIconColor(PropertyReader& reader, std::string_view name, Invalidation what) {
    if (const core::Json* value = reader.take(name, what)) {
        iconColor = IconColor::fromJson(*value, reader.getQualifiedName(name));
    }
}

core::Json ButtonBase::writeIconColor(std::string_view) const {
    return iconColor.toJson();
}

math::Vec2 ButtonBase::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const std::string_view label = context.getText(text);
    const math::Vec2 size = Widgets::measureButton(context, label, !icon.empty(), variant, content, constraints.getAvailableWidth());
    if (const std::optional<float> firstLine = Widgets::getButtonBaseline(context, size, label, !icon.empty(), variant, content)) {
        reportBaseline(*firstLine);
    }

    return size;
}

bool ButtonBase::pressButton(Context& context, const math::Rect& bounds) {
    const bool clicked = Widgets::interact(context, bounds, context.getMetric(Theme::Metric::ControlRadius)).clicked;

    if (takeFocusRequest()) {
        Widgets::focusItem(context);
    }

    if (clicked) {
        context.playSound(Theme::Sound::Press);
    }

    return clicked;
}

void ButtonBase::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const float iconSize = context.getMetric(Theme::Metric::IconSize);
    const graphics::Texture iconTexture = icon.empty() ? graphics::Texture{} : context.getImage(icon, {iconSize, iconSize});
    Widgets::paintButtonLabel(painter, context, paintContext.getBounds(), context.getText(text), icon.empty() ? nullptr : &iconTexture, variant, iconColor, content, getInteraction());
}

void ButtonBase::paintHighlight(PaintContext& paintContext, Painter& painter) {
    Widgets::paintButtonSurface(painter, paintContext.getContext(), paintContext.getBounds(), variant, isButtonChecked(), getInteraction());
}

bool ButtonBase::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Button;
    element.label.assign(context.getText(text));
    element.actions = platform::AccessibilityElement::Activate;
    return true;
}

} // namespace haylen::ui
