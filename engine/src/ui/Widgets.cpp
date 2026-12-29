#include "ui/Widgets.hpp"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <memory>
#include <numbers>
#include <optional>

#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/Style.hpp"
#include "haylen/ui/Alignment.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/input/PointerRegion.hpp"
#include "haylen/ui/layers/GuiLayer.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"

namespace haylen::ui {

float Widgets::getAscent(Context& context, Theme::Font font) {
    const std::shared_ptr<text::FontFamily> family = context.getFontFamily(font);
    const text::FontFamily::Selection face = family->select(context.isFontBold(font), context.isFontItalic(font), false);
    return face.font->getAscent(context.getFontSize(font));
}

float Widgets::getFirstBaseline(Context& context, Theme::Font font, const text::Layout& laid) {
    return laid.lines.empty() ? getAscent(context, font) : laid.lines.front().baseline;
}

float Widgets::getParagraphBaseline(Context& context, Theme::Font font, std::string_view label, float wrapWidth) {
    const text::Style style = Typography::getStyle(context, font, wrapWidth);
    const std::shared_ptr<const text::Layout> laid = Typography::layout(context, font, label, style);
    return getFirstBaseline(context, font, *laid);
}

float Widgets::getAlignedBaseline(Context& context, Theme::Font font, float height) {
    return (height - Typography::getLineHeight(context, font)) * 0.5F + getAscent(context, font);
}

math::Color Widgets::mix(math::Color base, math::Color overlay) noexcept {
    const float amount = overlay.a;
    return {base.r + (overlay.r - base.r) * amount, base.g + (overlay.g - base.g) * amount, base.b + (overlay.b - base.b) * amount, std::max(base.a, amount)};
}

Widgets::SurfaceSet Widgets::getSurfaces(ButtonVariant variant) noexcept {
    switch (variant) {
    case ButtonVariant::Primary:
        return {Theme::Surface::ButtonPrimary, Theme::Surface::ButtonPrimaryHover, Theme::Surface::ButtonPrimaryPressed};
    case ButtonVariant::Destructive:
        return {Theme::Surface::ButtonDestructive, Theme::Surface::ButtonDestructiveHover, Theme::Surface::ButtonDestructivePressed};
    default:
        return {Theme::Surface::Button, Theme::Surface::ButtonHover, Theme::Surface::ButtonPressed};
    }
}

const Theme::Image* Widgets::getStateImage(Context& context, const SurfaceSet& set, const InteractionState& state) {
    if (state.has(InteractionState::State::Pressed) && context.getSurface(set.pressed) != nullptr) {
        return context.getSurface(set.pressed);
    }

    if (state.has(InteractionState::State::Hovered) && context.getSurface(set.hover) != nullptr) {
        return context.getSurface(set.hover);
    }

    return context.getSurface(set.normal);
}

Widgets::ToneColors Widgets::getToneColors(Tone tone) noexcept {
    switch (tone) {
    case Tone::Accent:
        return {Theme::Color::Accent, Theme::Color::OnAccent, Theme::Color::AccentBackground, Theme::Color::AccentText};
    case Tone::Success:
        return {Theme::Color::Success, Theme::Color::OnSuccess, Theme::Color::SuccessBackground, Theme::Color::SuccessText};
    case Tone::Warning:
        return {Theme::Color::Warning, Theme::Color::OnWarning, Theme::Color::WarningBackground, Theme::Color::WarningText};
    case Tone::Danger:
        return {Theme::Color::Danger, Theme::Color::OnDanger, Theme::Color::DangerBackground, Theme::Color::DangerText};
    case Tone::Information:
        return {Theme::Color::Information, Theme::Color::OnInformation, Theme::Color::InformationBackground, Theme::Color::InformationText};
    case Tone::Neutral:
        break;
    }

    return {Theme::Color::BorderStrong, Theme::Color::Text, Theme::Color::Hover, Theme::Color::TextMuted};
}

Widgets::Interaction Widgets::interact(Context& context, const math::Rect2D& bounds, float radius, std::string_view label, bool navigable) {
    return interactPart(context, bounds, radius, label, navigable, false);
}

Widgets::Interaction Widgets::drag(Context& context, const math::Rect2D& bounds, float radius, std::string_view label, bool navigable) {
    return interactPart(context, bounds, radius, label, navigable, true);
}

Widgets::Interaction Widgets::interactPart(Context& context, const math::Rect2D& bounds, float radius, std::string_view label, bool navigable, bool claims) {
    const ItemStack::Id id = context.getId(label);

    // Parts scrolled out of view still register, so navigation can reach them and scroll them in. Parts that never take the focus, such as the arrows of a stepper, stay out of navigation.
    if (navigable) {
        context.getFocus().addTarget(id, bounds);
    }

    // A control that cannot take the focus keeps it where it was when pressed, so a key that also plays the game never presses it. A screen reader presses a control out of view too, which the focus then scrolls in.
    const bool takesFocus = navigable && context.getFocus().isFocusable();
    const FocusNavigator::Activation activation = context.getFocus().takeActivation(id, takesFocus);
    Interaction interaction{.clicked = activation.pressed, .clicks = activation.pressed ? 1 : 0, .id = id, .bounds = bounds};
    if (!isVisible(context, bounds)) {
        return interaction;
    }

    context.addPointerPart(bounds, id, claims);
    Component* node = context.getDrawingNode();
    bool hovered = false;
    bool held = false;
    if (node != nullptr && !context.isDisabled()) {
        const PointerState& pointer = node->getPointerState();
        const std::optional<PointerState::Press>& press = pointer.getPress();
        const bool pressed = press && press->part == id;
        const PointerState::Look look = pointer.getLook(id, context.getTime());
        held = look.pressed;
        hovered = pointer.getHoveredPart() == id || (held && (!pressed || press->over == id));
        if (look.change) {
            context.requestFrameAfter(*look.change);
        }

        if (pressed && press->tapped && press->over == id) {
            interaction.clicked = true;
            interaction.clicks = press->clicks;
        }

        if (pressed && navigable) {
            context.focusPress(*press, id, bounds);
        }
    }

    held = held || activation.held;
    interaction.state.set(InteractionState::State::Hovered, hovered);
    interaction.state.set(InteractionState::State::Pressed, held);
    if (node != nullptr) {
        if (hovered) {
            node->addInteraction(InteractionState::State::Hovered);
        }

        if (held) {
            node->addInteraction(InteractionState::State::Pressed);
        }

        node->addPartState(id, interaction.state);
    }

    showFocusRing(context, bounds, id, radius);
    return interaction;
}

Widgets::Interaction Widgets::interactRegion(Context& context, GuiLayer& layer, const std::shared_ptr<PointerRegion>& region, const math::Rect2D& area, ItemStack::Id id) {
    layer.showRegion(region, area, context.getPointerPane());
    PointerState& pointer = region->getState();
    const std::optional<PointerState::Press>& press = pointer.getPress();
    const bool held = press && press->isHeld();
    const bool over = press && press->over == PointerRegion::kWhole;
    Interaction interaction{.clicked = press && press->tapped && over, .id = id, .bounds = area};
    interaction.state.set(InteractionState::State::Hovered, pointer.getHoveredPart() == PointerRegion::kWhole || (held && over));
    interaction.state.set(InteractionState::State::Pressed, held);
    pointer.settle();
    return interaction;
}

bool Widgets::isVisible(const Context& context, const math::Rect2D& bounds) {
    const math::Rect2D shown = context.getPaneReshape().apply(bounds);
    return shown.intersects(context.getBackend().getClip());
}

// The line runs a gap away from the edge of the control, and it may reach past the clip of a scrolled area so an item at the edge still shows it whole. The layers of a node lie under the overlays it opens, so an overlay shows the focus of its controls itself.
void Widgets::showFocusRing(Context& context, const math::Rect2D& bounds, ItemStack::Id id, float radius) {
    Component* node = context.getDrawingNode();
    if (node == nullptr || context.getFocus().isDrawingOverlay() || !context.getFocus().isRingShown(id)) {
        return;
    }

    const std::optional<math::Rect2D> clip = context.getClip();
    if (!clip) {
        return;
    }

    const graphics2d::Box2D::Outline& outline = node->getPartStyle("focusRing").box.outline;
    const float distance = outline.offset + outline.width;
    const math::Rect2D ring = bounds.intersection(*clip).expanded(distance);

    // The ring of an item that covers its whole node follows the polygon of the node, and an item that the clip cuts shows the frame of what is left of it.
    const bool whole = bounds == node->getBounds() && bounds.intersection(*clip) == bounds;
    node->setFocusRing(ring, radius, !clip->contains(ring), whole ? node->getPolygon() : nullptr);
}

// A theme with a focus ring surface frames the control with its image instead of the line, besides a control in the form of a polygon, which the line follows.
void Widgets::paintFocusRing(Painter& painter, Context& context, const math::Rect2D& ring, float radius, bool clipped, const graphics2d::Box2D::Outline& outline, const std::shared_ptr<const graphics2d::PolygonShape2D>& polygon) {
    if (clipped) {
        painter.pushClip(ring, 0.0F, Painter::ClipMode::Replace);
    }

    const float rounding = radius + outline.offset + outline.width;
    if (polygon != nullptr) {
        graphics2d::Box2D box;
        box.polygon = polygon;
        box.outline = outline;
        painter.drawBox(ring.expanded(-outline.offset - outline.width), box);
    } else if (const Theme::Image* image = context.getSurface(Theme::Surface::FocusRing)) {
        Surfaces::drawNineSlice(painter, context, *image, ring, outline.color);
    } else {
        painter.drawShape({.bounds = ring, .radii = {rounding, rounding, rounding, rounding}, .color = math::Color::transparent(), .borderWidth = outline.width, .borderColor = outline.color});
    }

    if (clipped) {
        painter.popClip();
    }
}

void Widgets::focusItem(Context& context, ItemStack::Id part, const math::Rect2D& bounds) {
    context.getFocus().focus(part, bounds);
}

math::Vec2 Widgets::measureButton(Context& context, std::string_view label, bool hasIcon, ButtonVariant variant, const ButtonContent& content, float availableWidth) {
    const float height = context.getMetric(Theme::Metric::ControlHeight);
    const float icon = context.getMetric(Theme::Metric::IconSize);

    if (variant == ButtonVariant::Icon) {
        return {height, height};
    }

    const float textWidth = label.empty() ? 0.0F : Typography::measure(context, Theme::Font::Button, label).x;
    if (variant == ButtonVariant::Link) {
        return {textWidth, Typography::getLineHeight(context, Theme::Font::Button)};
    }

    const math::Insets padding = Surfaces::getPadding(context, getSurfaces(variant).normal);
    const float inner = std::max(0.0F, availableWidth - padding.getHorizontal());
    if (content.iconPlacement == IconPlacement::Top && hasIcon) {
        const float labelHeight = label.empty() ? 0.0F : Typography::getLineHeight(context, Theme::Font::Button) + context.getMetric(Theme::Metric::ContentSpacing) * 0.5F;
        const float stacked = icon + labelHeight + context.getMetric(Theme::Metric::ControlPaddingY) + padding.getVertical();
        const float widest = std::max(textWidth, icon);
        return {std::max(widest + getContentEdge(context, inner, widest) * 2.0F + padding.getHorizontal(), height), std::max(stacked, height)};
    }

    const float iconRoom = hasIcon ? icon + (label.empty() ? 0.0F : context.getMetric(Theme::Metric::ContentSpacing)) : 0.0F;
    const float edges = getContentEdge(context, inner, textWidth + iconRoom) * 2.0F + padding.getHorizontal();
    const float room = std::max(0.0F, availableWidth - edges - iconRoom);
    if (textWidth > room && room > 0.0F) {
        const math::Vec2 wrapped = Typography::measure(context, Theme::Font::Button, label, room);
        const float wrappedHeight = wrapped.y + context.getMetric(Theme::Metric::ControlPaddingY) * 2.0F + padding.getVertical();
        return {std::max(wrapped.x + edges + iconRoom, height), std::max(wrappedHeight, height)};
    }

    return {std::max(textWidth + edges + iconRoom, height), height};
}

// Content keeps the control padding from both edges while it fits that way, and otherwise the content spacing, so a label that nearly fills its button stays on one line before it wraps.
float Widgets::getContentEdge(Context& context, float innerWidth, float contentWidth) {
    const float padding = context.getMetric(Theme::Metric::ControlPaddingX);
    const float edge = contentWidth + padding * 2.0F <= innerWidth ? padding : context.getMetric(Theme::Metric::ContentSpacing);
    return std::min(edge, innerWidth * 0.5F);
}

void Widgets::paintButtonSurface(Painter& painter, Context& context, const math::Rect2D& bounds, ButtonVariant variant, bool checked, const InteractionState& state) {
    if (variant == ButtonVariant::Link) {
        return;
    }

    const bool hovered = state.has(InteractionState::State::Hovered);
    const bool pressed = state.has(InteractionState::State::Pressed);
    const SurfaceSet surfaces = getSurfaces(variant);
    const Theme::Image* textured = getStateImage(context, surfaces, state);
    math::Color fill = context.getColor(Theme::Color::Raised);
    std::optional<math::Color> border = context.getColor(Theme::Color::Border);
    if (variant == ButtonVariant::Primary || variant == ButtonVariant::Destructive) {
        const bool primary = variant == ButtonVariant::Primary;
        const Theme::Color heldFill = primary ? Theme::Color::AccentStrong : Theme::Color::DangerStrong;
        const Theme::Color hoverFill = primary ? Theme::Color::AccentHover : Theme::Color::DangerHover;
        const Theme::Color restFill = primary ? Theme::Color::Accent : Theme::Color::Danger;
        const Theme::Color shown = hovered ? hoverFill : restFill;
        fill = context.getColor(pressed ? heldFill : shown);
        border.reset();
    } else if (variant == ButtonVariant::Toolbar || variant == ButtonVariant::Icon) {
        fill = checked ? context.getColor(Theme::Color::Selection) : math::Color::transparent();
        border.reset();
    }

    if (variant != ButtonVariant::Primary && variant != ButtonVariant::Destructive) {
        if (pressed) {
            fill = mix(fill, context.getColor(Theme::Color::Pressed));
        } else if (hovered) {
            fill = mix(fill, context.getColor(Theme::Color::Hover));
        }
    }

    if (textured != nullptr) {
        Surfaces::drawNineSlice(painter, context, *textured, bounds, fill);
    } else {
        Surfaces::draw(painter, context, surfaces.normal, bounds, fill, border);
    }

    if (checked && textured != nullptr) {
        Surfaces::fill(painter, bounds, context.getColor(Theme::Color::Selection), context.getMetric(Theme::Metric::ControlRadius));
    }
}

void Widgets::paintButtonLabel(Painter& painter, Context& context, const math::Rect2D& bounds, std::string_view label, const graphics::Texture* icon, ButtonVariant variant, const IconColor& iconColor, const ButtonContent& content, const InteractionState& state, math::Color textColor) {
    if (variant == ButtonVariant::Link) {
        Typography::drawAligned(painter, context, Theme::Font::Button, bounds, textColor, label, Alignment::Start);

        if (state.has(InteractionState::State::Hovered)) {
            const float y = LayoutContext::floorTo(bounds.y + (bounds.height + Typography::getLineHeight(context, Theme::Font::Button)) * 0.5F, context.getBackend().getDensity().y);
            const float lineWidth = std::min(Typography::measure(context, Theme::Font::Button, label).x, bounds.width);
            const math::Rect2D underline = context.mirror({bounds.x, y, lineWidth, 0.0F}, bounds);
            line(painter, {underline.x, y}, {underline.getRight(), y}, 1.0F, textColor);
        }

        return;
    }

    const SurfaceSet surfaces = getSurfaces(variant);
    const math::Color iconTint = iconColor.resolve(context, variant == ButtonVariant::Icon || variant == ButtonVariant::Toolbar ? textColor : math::Color::white());
    const graphics::Texture* shownIcon = icon != nullptr && icon->isValid() ? icon : nullptr;
    paintButtonContent(painter, context, bounds.inset(Surfaces::getPadding(context, surfaces.normal)), label, shownIcon, textColor, iconTint, content);
}

math::Color Widgets::getButtonTextColor(Context& context, ButtonVariant variant, const InteractionState& state) {
    switch (variant) {
    case ButtonVariant::Link:
        return context.getColor(state.has(InteractionState::State::Hovered) ? Theme::Color::AccentHover : Theme::Color::AccentText);
    case ButtonVariant::Primary:
        return context.getColor(Theme::Color::OnAccent);
    case ButtonVariant::Destructive:
        return context.getColor(Theme::Color::OnDanger);
    default:
        return context.getColor(Theme::Color::Text);
    }
}

float Widgets::centerAcross(Context& context, const math::Rect2D& bounds, float height) {
    return LayoutContext::alignTo(Alignment::Center, bounds.y, bounds.height, height, context.getBackend().getDensity().y);
}

Widgets::ButtonParts Widgets::placeButtonContent(Context& context, const math::Rect2D& inner, std::string_view label, float iconSize, const ButtonContent& content) {
    const float spacing = context.getMetric(Theme::Metric::ContentSpacing);
    const float measured = label.empty() ? 0.0F : Typography::measure(context, Theme::Font::Button, label).x;
    const bool stacked = content.iconPlacement == IconPlacement::Top && iconSize > 0.0F;
    const float iconRoom = iconSize > 0.0F ? iconSize + (label.empty() ? 0.0F : spacing) : 0.0F;
    const float edge = getContentEdge(context, inner.width, stacked ? std::max(measured, iconSize) : measured + iconRoom);
    const float start = inner.x + edge;
    const float room = std::max(0.0F, inner.width - edge * 2.0F);
    const float density = context.getBackend().getDensity().x;
    ButtonParts parts;

    if (stacked) {
        const float lineHeight = label.empty() ? 0.0F : Typography::getLineHeight(context, Theme::Font::Button);
        const float gap = label.empty() ? 0.0F : spacing * 0.5F;
        const float top = centerAcross(context, inner, iconSize + gap + lineHeight);
        const float iconX = LayoutContext::alignTo(content.justify, start, room, iconSize, density);
        parts.icon = {iconX, top, iconSize, iconSize};

        if (!label.empty()) {
            const float labelWidth = std::min(measured, room);
            const float labelX = LayoutContext::alignTo(content.justify, start, room, labelWidth, density);
            parts.label = {labelX, top + iconSize + gap, labelWidth, lineHeight};
            parts.labelShown = true;
        }

        return parts;
    }

    // A label wider than its room wraps there, on lines that keep the alignment of the content.
    const float textRoom = std::max(0.0F, room - iconRoom);
    parts.wrapped = measured > textRoom && textRoom > 0.0F;
    const math::Vec2 singleLine{std::min(measured, textRoom), Typography::getLineHeight(context, Theme::Font::Button)};
    const math::Vec2 text = parts.wrapped ? Typography::measureWithin(context, Theme::Font::Button, label, textRoom) : singleLine;
    const float contentWidth = iconSize + text.x + (iconSize > 0.0F && text.x > 0.0F ? spacing : 0.0F);
    float x = LayoutContext::alignTo(content.justify, start, room, contentWidth, density);
    if (iconSize > 0.0F) {
        parts.icon = {x, centerAcross(context, inner, iconSize), iconSize, iconSize};
        x += iconSize + spacing;
    }

    parts.label = parts.wrapped ? math::Rect2D{x, centerAcross(context, inner, text.y), text.x, text.y} : math::Rect2D{x, inner.y, text.x, inner.height};
    parts.labelShown = parts.wrapped || text.x > 0.0F;
    return parts;
}

void Widgets::paintButtonContent(Painter& painter, Context& context, const math::Rect2D& inner, std::string_view label, const graphics::Texture* icon, math::Color textColor, math::Color iconColor, const ButtonContent& content) {
    const float iconSize = icon != nullptr ? context.getMetric(Theme::Metric::IconSize) : 0.0F;
    const ButtonParts parts = placeButtonContent(context, inner, label, iconSize, content);
    if (iconSize > 0.0F) {
        painter.drawImage(*icon, context.mirror(parts.icon, inner), iconColor);
    }

    if (!parts.labelShown) {
        return;
    }

    const math::Rect2D labelBounds = context.mirror(parts.label, inner);
    if (parts.wrapped) {
        Typography::drawParagraph(painter, context, Theme::Font::Button, labelBounds, textColor, label, content.justify == Alignment::Center ? Alignment::Center : Alignment::Start);
    } else {
        Typography::drawAligned(painter, context, Theme::Font::Button, labelBounds, textColor, label, Alignment::Start);
    }
}

// A link draws its label centered across its height, and every other variant where `placeButtonContent` puts it inside its surface.
std::optional<float> Widgets::getButtonBaseline(Context& context, math::Vec2 size, std::string_view label, bool hasIcon, ButtonVariant variant, const ButtonContent& content) {
    if (label.empty()) {
        return std::nullopt;
    }

    if (variant == ButtonVariant::Link) {
        return getAlignedBaseline(context, Theme::Font::Button, size.y);
    }

    const math::Rect2D bounds{0.0F, 0.0F, size.x, size.y};
    const math::Rect2D inner = bounds.inset(Surfaces::getPadding(context, getSurfaces(variant).normal));
    const float iconSize = hasIcon ? context.getMetric(Theme::Metric::IconSize) : 0.0F;
    const ButtonParts parts = placeButtonContent(context, inner, label, iconSize, content);
    if (!parts.labelShown) {
        return std::nullopt;
    }

    if (parts.wrapped) {
        return parts.label.y + getParagraphBaseline(context, Theme::Font::Button, label, parts.label.width);
    }

    return parts.label.y + getAlignedBaseline(context, Theme::Font::Button, parts.label.height);
}

math::Vec2 Widgets::measureChoice(Context& context, std::string_view label, float availableWidth) {
    const float box = context.getMetric(Theme::Metric::ChoiceSize);
    return measureChoiceRow(context, label, box, box, availableWidth);
}

math::Vec2 Widgets::measureChoiceRow(Context& context, std::string_view label, float mark, float markHeight, float availableWidth) {
    const float spacing = context.getMetric(Theme::Metric::ContentSpacing);
    const float wrapWidth = std::max(1.0F, availableWidth - mark - spacing);
    const math::Vec2 text = label.empty() ? math::Vec2{0.0F, Typography::getLineHeight(context, Theme::Font::Body)} : Typography::measure(context, Theme::Font::Body, label, wrapWidth);
    const float width = mark + (label.empty() ? 0.0F : spacing + text.x);
    const float height = std::max(markHeight, text.y) + context.getMetric(Theme::Metric::ControlPaddingY);
    return {width, std::max(height, context.getMetric(Theme::Metric::ControlHeight))};
}

math::Rect2D Widgets::placeChoiceLabel(Context& context, const math::Rect2D& bounds, float mark, std::string_view label) {
    const float spacing = context.getMetric(Theme::Metric::ContentSpacing);
    const float width = std::max(0.0F, bounds.width - mark - spacing);
    const float height = Typography::measure(context, Theme::Font::Body, label, width).y;
    return {bounds.x + mark + spacing, centerAcross(context, bounds, height), width, height};
}

void Widgets::paintChoiceLabel(Painter& painter, Context& context, const math::Rect2D& bounds, float mark, std::string_view label) {
    if (label.empty()) {
        return;
    }

    const math::Rect2D area = placeChoiceLabel(context, bounds, mark, label);
    Typography::drawParagraph(painter, context, Theme::Font::Body, context.mirror(area, bounds), context.getColor(Theme::Color::Text), label, Alignment::Start);
}

std::optional<float> Widgets::getChoiceBaseline(Context& context, math::Vec2 size, std::string_view label) {
    return getChoiceRowBaseline(context, size, context.getMetric(Theme::Metric::ChoiceSize), label);
}

std::optional<float> Widgets::getToggleBaseline(Context& context, math::Vec2 size, std::string_view label) {
    return getChoiceRowBaseline(context, size, context.getMetric(Theme::Metric::ToggleWidth), label);
}

std::optional<float> Widgets::getChoiceRowBaseline(Context& context, math::Vec2 size, float mark, std::string_view label) {
    if (label.empty()) {
        return std::nullopt;
    }

    const math::Rect2D area = placeChoiceLabel(context, {0.0F, 0.0F, size.x, size.y}, mark, label);
    return area.y + getParagraphBaseline(context, Theme::Font::Body, label, area.width);
}

void Widgets::paintCheckMark(Painter& painter, Context& context, const math::Rect2D& bounds, bool value, const ResolvedStyle::Part& box, const ResolvedStyle::Part& mark) {
    const float size = context.getMetric(Theme::Metric::ChoiceSize);
    const math::Rect2D area = context.mirror({bounds.x, centerAcross(context, bounds, size), size, size}, bounds);
    Surfaces::drawBox(painter, context, area, box);

    if (value && box.image == nullptr) {
        const float padding = size * 0.22F;
        checkMark(painter, {area.x + padding, area.y + padding}, size - padding * 2.0F, mark.textColor.value_or(context.getColor(Theme::Color::OnAccent)));
    }
}

void Widgets::paintRadioMark(Painter& painter, Context& context, const math::Rect2D& bounds, bool selected, const InteractionState& state) {
    const float size = context.getMetric(Theme::Metric::ChoiceSize);
    const math::Rect2D circle = context.mirror({bounds.x, bounds.getCenter().y - size * 0.5F, size, size}, bounds);
    math::Color fill = context.getColor(Theme::Color::Raised);
    if (state.has(InteractionState::State::Hovered)) {
        fill = mix(fill, context.getColor(Theme::Color::Hover));
    }

    const Theme::Image* image = context.getSurface(selected ? Theme::Surface::RadioSelected : Theme::Surface::Radio);
    if (image != nullptr) {
        Surfaces::drawNineSlice(painter, context, *image, circle, selected ? context.getColor(Theme::Color::Accent) : fill);
    } else {
        // The ring runs inside the circle of the mark, so it never reaches past its size.
        const float half = size * 0.5F;
        const math::Color border = context.getColor(selected ? Theme::Color::Accent : Theme::Color::BorderStrong);
        painter.drawShape({.bounds = circle, .radii = {half, half, half, half}, .color = fill, .borderWidth = context.getMetric(Theme::Metric::BorderWidth), .borderColor = border});
    }

    if (selected && image == nullptr) {
        const float dot = size * 0.25F;
        painter.drawShape({.bounds = math::Rect2D::fromCenter(circle.getCenter(), {dot * 2.0F, dot * 2.0F}), .radii = {dot, dot, dot, dot}, .color = context.getColor(Theme::Color::Accent)});
    }
}

math::Vec2 Widgets::measureToggle(Context& context, std::string_view label, float availableWidth) {
    return measureChoiceRow(context, label, context.getMetric(Theme::Metric::ToggleWidth), context.getMetric(Theme::Metric::ToggleHeight), availableWidth);
}

// The knob slides toward its side over the transition duration of the theme, and the item stack keeps where it was.
float Widgets::slideToggle(Context& context, ItemStack::Id item, bool value) {
    float& position = context.getItems().getValue(item, value ? 1.0F : 0.0F);
    const float target = value ? 1.0F : 0.0F;
    const float duration = context.getMetric(Theme::Metric::TransitionDuration);
    const float step = duration > 0.0F ? context.getDeltaSeconds() / duration : 1.0F;
    position = position < target ? std::min(target, position + step) : std::max(target, position - step);
    if (position != target) {
        context.requestFrame();
    }

    return position * position * (3.0F - 2.0F * position);
}

// The track never moves or changes its shape: the on color fades in over the whole groove while the knob slides, and a right-to-left UI mirrors the switch, which then turns on toward the left.
void Widgets::paintToggleMark(Painter& painter, Context& context, const math::Rect2D& bounds, float eased, const InteractionState& state, const ResolvedStyle::Part& track, const ResolvedStyle::Part& knob) {
    const float width = context.getMetric(Theme::Metric::ToggleWidth);
    const float height = context.getMetric(Theme::Metric::ToggleHeight);
    const math::Rect2D trackRect = context.mirror({bounds.x, centerAcross(context, bounds, height), width, height}, bounds);
    std::optional<math::Color> layer;
    if (state.has(InteractionState::State::Pressed)) {
        layer = context.getColor(Theme::Color::Pressed);
    } else if (state.has(InteractionState::State::Hovered)) {
        layer = context.getColor(Theme::Color::Hover);
    }

    const math::Color on = layer ? mix(context.getColor(Theme::Color::Accent), *layer) : context.getColor(Theme::Color::Accent);
    if (track.image == nullptr && context.getSurface(Theme::Surface::TrackFill) == nullptr) {
        // Flat colors fade the on color into the track itself, so the edge of the track never shows a rim of its own color around a fill on top of it.
        ResolvedStyle::Part faded = track;
        faded.box.background.color = mix(track.box.background.color, on.withAlpha(on.a * eased));
        Surfaces::drawBox(painter, context, trackRect, faded);
    } else {
        Surfaces::drawBox(painter, context, trackRect, track);

        if (eased > 0.0F) {
            const math::Rect2D groove = trackRect.inset(Surfaces::getPadding(context, Theme::Surface::Track));
            painter.pushOpacity(eased);
            Surfaces::draw(painter, context, Theme::Surface::TrackFill, groove, on, std::nullopt, groove.height * 0.5F);
            painter.popOpacity();
        }
    }

    const float inset = std::min(context.getMetric(Theme::Metric::ToggleKnobInset), height * 0.5F);
    const float side = height - inset * 2.0F;
    const math::Rect2D knobRect = context.mirror({trackRect.x + inset + (width - side - inset * 2.0F) * eased, trackRect.y + inset, side, side}, trackRect);
    Surfaces::drawBox(painter, context, knobRect, knob);
}

Widgets::SliderInteraction Widgets::slider(Context& context, const math::Rect2D& bounds, double& value, double minimum, double maximum, double step) {
    const ItemStack::Id id = context.getId("##slider");
    context.getFocus().addTarget(id, bounds);

    SliderInteraction result{.id = id, .bounds = bounds};
    Component* node = context.getDrawingNode();
    if (!isVisible(context, bounds) || node == nullptr) {
        return result;
    }

    context.addPointerPart(bounds, id, true);
    const PointerState& pointer = node->getPointerState();
    const std::optional<PointerState::Press>& press = pointer.getPress();
    const bool enabled = !context.isDisabled();
    const bool pressed = enabled && press && press->part == id;
    const bool held = pressed && press->isHeld();
    const bool hovered = enabled && (pointer.getHoveredPart() == id || held);
    if (pressed) {
        context.focusPress(*press, id, bounds);
    }

    // The knob travels inside the track by its own size and a padding of two units, and a press that goes down on the knob keeps its offset from the middle of the knob, so the knob never jumps under the pointer. A right-to-left slider grows toward the left.
    const double before = value;
    if (held) {
        const float knob = context.getMetric(Theme::Metric::SliderKnobSize);
        const float padding = 2.0F;
        const float travel = bounds.width - padding * 2.0F;
        const float grab = std::min(knob, travel);
        const float usable = travel - grab;
        const float start = bounds.x + padding + grab * 0.5F;
        const double from = context.isRightToLeft() ? maximum : minimum;
        const double to = context.isRightToLeft() ? minimum : maximum;
        float& grabOffset = context.getItems().getValue(id, 0.0F);
        if (press->began) {
            const double ratio = to != from ? (std::clamp(value, minimum, maximum) - from) / (to - from) : 0.0;
            const float knobAt = start + usable * static_cast<float>(ratio);
            const bool onKnob = std::abs(press->start.x - knobAt) <= grab * 0.5F + 1.0F;
            grabOffset = onKnob ? press->start.x - knobAt : 0.0F;
        }

        const float ratio = usable > 0.0F ? std::clamp((press->position.x - grabOffset - start) / usable, 0.0F, 1.0F) : 0.0F;
        value = from + (to - from) * static_cast<double>(ratio);
    }

    // Only a value the player moves lands on the step, so a value given off the step stays as it is until then.
    if (value != before) {
        value = snap(value, minimum, maximum, step);
    }

    showFocusRing(context, bounds, id, bounds.height * 0.5F);
    result.changed = value != before;
    result.state.set(InteractionState::State::Hovered, hovered);
    result.state.set(InteractionState::State::Pressed, held);
    if (hovered) {
        node->addInteraction(InteractionState::State::Hovered);
    }

    if (held) {
        node->addInteraction(InteractionState::State::Pressed);
    }

    node->addPartState(id, result.state);
    return result;
}

void Widgets::paintSlider(Painter& painter, Context& context, const math::Rect2D& bounds, double value, double minimum, double maximum, const ResolvedStyle::Part& track, const ResolvedStyle::Part& fill, const ResolvedStyle::Part& knob) {
    const float knobSize = context.getMetric(Theme::Metric::SliderKnobSize);
    const float trackHeight = context.getMetric(Theme::Metric::SliderTrackHeight);
    const float span = maximum > minimum ? static_cast<float>((value - minimum) / (maximum - minimum)) : 0.0F;
    const math::Rect2D trackRect{bounds.x + knobSize * 0.5F, centerAcross(context, bounds, trackHeight), bounds.width - knobSize, trackHeight};
    const math::Rect2D groove = trackRect.inset(Surfaces::getPadding(context, Theme::Surface::Track));
    const math::Rect2D filled = context.mirror({groove.x, groove.y, groove.width * span, groove.height}, groove);
    Surfaces::drawBox(painter, context, trackRect, track);
    Surfaces::drawBox(painter, context, filled, fill);

    const math::Rect2D knobRect = context.mirror({trackRect.x + trackRect.width * span - knobSize * 0.5F, centerAcross(context, bounds, knobSize), knobSize, knobSize}, trackRect);
    Surfaces::drawBox(painter, context, knobRect, knob);
}

double Widgets::snap(double value, double minimum, double maximum, double step) noexcept {
    if (step <= 0.0) {
        return std::clamp(value, minimum, maximum);
    }

    return std::clamp(minimum + std::round((value - minimum) / step) * step, minimum, maximum);
}

math::Rect2D Widgets::paintProgress(Painter& painter, Context& context, const math::Rect2D& bounds, float value, const ResolvedStyle::Part& track, const ResolvedStyle::Part& fill) {
    const float amount = std::clamp(value, 0.0F, 1.0F);
    Surfaces::drawBox(painter, context, bounds, track);

    if (amount <= 0.0F) {
        return {};
    }

    // The fill stays inside the padding of the track surface, so a framed bar image keeps its frame visible, and a flat fill never gets shorter than its rounded ends.
    const math::Rect2D groove = bounds.inset(Surfaces::getPadding(context, Theme::Surface::Track));
    const float shortest = fill.image != nullptr ? 0.0F : groove.height;
    const math::Rect2D filled = context.mirror({groove.x, groove.y, std::max(groove.width * amount, shortest), groove.height}, groove);
    Surfaces::drawBox(painter, context, filled, fill);
    return filled;
}

// The stroke is a band along the edge of a circle that reaches half its width past the radius, cut to three quarters of a turn.
void Widgets::paintSpinner(Painter& painter, Context& context, math::Vec2 center, float radius, math::Color color) {
    constexpr float kShare = 0.75F;
    const auto start = static_cast<float>(std::fmod(context.getTime() * 6.0, 2.0 * std::numbers::pi));
    paintArc(painter, center, radius, start, kShare, color);
}

// The ring opens at its top and closes clockwise.
void Widgets::paintRing(Painter& painter, math::Vec2 center, float radius, float share, math::Color color) {
    paintArc(painter, center, radius, -std::numbers::pi_v<float> * 0.5F, share, color);
}

void Widgets::paintArc(Painter& painter, math::Vec2 center, float radius, float start, float share, math::Color color) {
    const float stroke = std::max(2.0F, radius * 0.2F);
    const float outer = radius + stroke * 0.5F;
    painter.drawShape({.bounds = math::Rect2D::fromCenter(center, {outer * 2.0F, outer * 2.0F}), .radii = {outer, outer, outer, outer}, .startAngle = start, .sweep = std::numbers::pi_v<float> * 2.0F * share, .color = math::Color::transparent(), .borderWidth = stroke, .borderColor = color});
}

// The mark is the corner of a rectangle turned by an eighth of a turn, whose border along two sides forms the two strokes, with the quarter of the rectangle around that corner kept. The short stroke runs a third of the size up and to the left of the corner and the long one twice as far up and to the right, as check marks are drawn.
void Widgets::checkMark(Painter& painter, math::Vec2 origin, float size, math::Color color) {
    constexpr float kTurn = std::numbers::pi_v<float> * 0.25F;
    const float stroke = std::max(size / 5.0F, 1.0F);
    const float side = size - stroke * 0.5F;
    const float third = side / 3.0F;
    const math::Vec2 corner{origin.x + stroke * 0.25F + third, origin.y + stroke * 0.25F + side - third * 0.5F};
    const float shortArm = third * std::numbers::sqrt2_v<float>;
    const float longArm = shortArm * 2.0F;
    const math::Vec2 reach{(shortArm - longArm) * std::cos(kTurn), (shortArm + longArm) * std::sin(kTurn)};
    const math::Vec2 extent{(shortArm + stroke * 0.5F) * 2.0F, (longArm + stroke * 0.5F) * 2.0F};
    painter.drawShape({.bounds = math::Rect2D::fromCenter(corner - reach, extent), .rotation = kTurn, .sweep = std::numbers::pi_v<float> * 0.5F, .color = math::Color::transparent(), .borderWidth = stroke, .borderColor = color});
}

// A line covers its width to the right of and below its points, from one point to the other, so a horizontal or vertical line on whole units covers whole units and a line along the top or left edge of an area stays inside it.
void Widgets::line(Painter& painter, math::Vec2 from, math::Vec2 to, float width, math::Color color) {
    const math::Vec2 delta = to - from;
    const float length = delta.getLength();
    if (length <= 0.0F) {
        return;
    }

    const math::Vec2 side = math::Vec2{std::fabs(delta.y), std::fabs(delta.x)} * (width * 0.5F / length);
    const math::Vec2 middle = (from + to) * 0.5F + side;
    painter.drawShape({.bounds = math::Rect2D::fromCenter(middle, {length, width}), .rotation = delta.getAngle(), .color = color});
}

void Widgets::cross(Painter& painter, math::Vec2 center, float arm, float width, math::Color color) {
    line(painter, {center.x - arm, center.y - arm}, {center.x + arm, center.y + arm}, width, color);
    line(painter, {center.x - arm, center.y + arm}, {center.x + arm, center.y - arm}, width, color);
}

bool Widgets::paintCover(Painter& painter, Context& context, std::string_view image, const math::Rect2D& bounds, math::Color tint, float radius) {
    const math::Vec2 natural = context.getImageSize(image);
    if (natural.x <= 0.0F || natural.y <= 0.0F || bounds.isEmpty()) {
        return false;
    }

    const float factor = std::max(bounds.width / natural.x, bounds.height / natural.y);
    const graphics::Texture texture = context.getImage(image, natural * factor);
    if (!texture.isValid()) {
        return false;
    }

    const math::Vec2 pixels{texture.getSize().x / natural.x, texture.getSize().y / natural.y};
    const math::Vec2 visible{bounds.width / factor, bounds.height / factor};
    painter.drawImage(texture, bounds, tint, {(natural.x - visible.x) * 0.5F * pixels.x, (natural.y - visible.y) * 0.5F * pixels.y, visible.x * pixels.x, visible.y * pixels.y}, radius);
    return true;
}

bool Widgets::closeImage(Painter& painter, Context& context, const math::Rect2D& area, const InteractionState& state) {
    const Theme::Image* image = getStateImage(context, {Theme::Surface::Close, Theme::Surface::CloseHover, Theme::Surface::ClosePressed}, state);
    if (image == nullptr) {
        return false;
    }

    Surfaces::drawNineSlice(painter, context, *image, area, context.getColor(Theme::Color::Danger));
    return true;
}

FocusDirection Widgets::mirror(const Context& context, FocusDirection direction) noexcept {
    if (!context.isRightToLeft() || (direction != FocusDirection::Left && direction != FocusDirection::Right)) {
        return direction;
    }

    return direction == FocusDirection::Left ? FocusDirection::Right : FocusDirection::Left;
}

int Widgets::getStep(const Context& context, FocusDirection direction) noexcept {
    return (direction == FocusDirection::Right) != context.isRightToLeft() ? 1 : -1;
}

// The chevron is two strokes with round ends that meet at the tip, a quarter of the size ahead of the center, and spread to the full size across it.
void Widgets::arrow(Painter& painter, Context& context, math::Vec2 center, float size, FocusDirection direction, math::Color color) {
    constexpr float kPi = std::numbers::pi_v<float>;
    float pointing = 0.0F;
    if (direction == FocusDirection::Down) {
        pointing = kPi * 0.5F;
    } else if (direction == FocusDirection::Up) {
        pointing = -kPi * 0.5F;
    } else if (direction == FocusDirection::Left) {
        pointing = kPi;
    }

    const math::Vec2 ahead = math::Vec2::fromAngle(pointing, size * 0.25F);
    const math::Vec2 across = math::Vec2::fromAngle(pointing + kPi * 0.5F, size * 0.5F);
    const math::Vec2 tip = center + ahead;
    const float thickness = std::max(context.getMetric(Theme::Metric::StrokeWidth), size * 0.16F);
    for (const math::Vec2 end : {center - ahead + across, center - ahead - across}) {
        const math::Vec2 arm = tip - end;
        const float half = thickness * 0.5F;
        painter.drawShape({.bounds = math::Rect2D::fromCenter((tip + end) * 0.5F, {arm.getLength() + thickness, thickness}), .radii = {half, half, half, half}, .rotation = arm.getAngle(), .color = color});
    }
}

} // namespace haylen::ui
