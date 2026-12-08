#include "ui/Widgets.hpp"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <memory>
#include <numbers>
#include <optional>

#include <imgui_internal.h>

#include "haylen/2d/graphics/Shape.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/Style.hpp"
#include "haylen/ui/Alignment.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/ImGuiConverter.hpp"
#include "haylen/ui/Surfaces.hpp"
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

Widgets::Interaction Widgets::interact(Context& context, const math::Rect& bounds, float radius, std::string_view label, ImGuiButtonFlags flags) {
    const ImGuiID id = ImGui::GetID(label.data(), label.data() + label.size());
    const ImRect box = ImGuiConverter::toImRect(bounds);

    // Items scrolled out of view still register, so navigation can reach them and scroll them in. Items that never take the focus, such as the arrows of a stepper, stay out of navigation.
    const bool shown = ImGui::ItemAdd(box, id);
    context.takePointer(bounds);

    if ((flags & ImGuiButtonFlags_NoNavFocus) == 0) {
        context.getFocus().addTarget(id, bounds);
    }

    if (!shown) {
        return {};
    }

    // A control that cannot take the focus keeps it where it was when clicked, so a key that also plays the game never presses it.
    ImGuiButtonFlags behavior = flags;
    if (!context.getFocus().isFocusable()) {
        behavior |= ImGuiButtonFlags_NoNavFocus;
    }

    bool hovered = false;
    bool held = false;
    Interaction interaction;
    interaction.clicked = ImGui::ButtonBehavior(box, id, &hovered, &held, behavior);
    interaction.state.set(InteractionState::State::Hovered, hovered);
    interaction.state.set(InteractionState::State::Pressed, held);
    if (Component* node = context.getDrawingNode()) {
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

bool Widgets::isVisible(const Context& context, const math::Rect& bounds) {
    const math::Rect shown = context.getWindowReshape().apply(bounds);
    return ImGui::IsRectVisible(ImGuiConverter::toImVec2(shown.getMin()), ImGuiConverter::toImVec2(shown.getMax()));
}

// The line runs a gap away from the edge of the control, and it may reach past the clip of a scrolled area so an item at the edge still shows it whole.
void Widgets::showFocusRing(Context& context, const math::Rect& bounds, ImGuiID id, float radius) {
    Component* node = context.getDrawingNode();
    if (node == nullptr || !context.getFocus().isRingShown(id)) {
        return;
    }

    const std::optional<math::Rect> clip = context.getClip();
    if (!clip) {
        return;
    }

    const float distance = context.getMetric(Theme::Metric::FocusGap) + context.getMetric(Theme::Metric::FocusWidth);
    const math::Rect ring = bounds.intersection(*clip).expanded(distance);
    node->setFocusRing(ring, radius, !clip->contains(ring));
}

// A theme with a focus ring surface frames the control with its image instead of the line.
void Widgets::paintFocusRing(Painter& painter, Context& context, const math::Rect& ring, float radius, bool clipped) {
    if (clipped) {
        painter.pushClip(ring, 0.0F, Painter::ClipMode::Replace);
    }

    const float width = context.getMetric(Theme::Metric::FocusWidth);
    const float rounding = radius + context.getMetric(Theme::Metric::FocusGap) + width;
    if (const Theme::Image* image = context.getSurface(Theme::Surface::FocusRing)) {
        Surfaces::drawNineSlice(painter, context, *image, ring, context.getColor(Theme::Color::Focus));
    } else {
        painter.drawShape({.bounds = ring, .radii = {rounding, rounding, rounding, rounding}, .color = math::Color::transparent(), .borderWidth = width, .borderColor = context.getColor(Theme::Color::Focus)});
    }

    if (clipped) {
        painter.popClip();
    }
}

void Widgets::focusItem(Context& context) {
    const math::Rect bounds = ImGuiConverter::toRect(GImGui->LastItemData.Rect);
    context.getFocus().focus(ImGui::GetItemID(), bounds);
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

void Widgets::paintButtonSurface(Painter& painter, Context& context, const math::Rect& bounds, ButtonVariant variant, bool checked, const InteractionState& state) {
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

void Widgets::paintButtonLabel(Painter& painter, Context& context, const math::Rect& bounds, std::string_view label, const graphics::Texture* icon, ButtonVariant variant, const IconColor& iconColor, const ButtonContent& content, const InteractionState& state) {
    if (variant == ButtonVariant::Link) {
        const bool hovered = state.has(InteractionState::State::Hovered);
        const math::Color color = context.getColor(hovered ? Theme::Color::AccentHover : Theme::Color::AccentText);
        Typography::drawAligned(painter, context, Theme::Font::Button, bounds, color, label, Alignment::Start);

        if (hovered) {
            const float y = std::floor(bounds.y + (bounds.height + Typography::getLineHeight(context, Theme::Font::Button)) * 0.5F);
            const float lineWidth = std::min(Typography::measure(context, Theme::Font::Button, label).x, bounds.width);
            const math::Rect underline = context.mirror({bounds.x, y, lineWidth, 0.0F}, bounds);
            line(painter, {underline.x, y}, {underline.getRight(), y}, 1.0F, color);
        }

        return;
    }

    math::Color textColor = context.getColor(Theme::Color::Text);
    if (variant == ButtonVariant::Primary || variant == ButtonVariant::Destructive) {
        textColor = context.getColor(variant == ButtonVariant::Primary ? Theme::Color::OnAccent : Theme::Color::OnDanger);
    }

    const SurfaceSet surfaces = getSurfaces(variant);
    const math::Color iconTint = iconColor.resolve(context, variant == ButtonVariant::Icon || variant == ButtonVariant::Toolbar ? textColor : math::Color::white());
    const graphics::Texture* shownIcon = icon != nullptr && icon->isValid() ? icon : nullptr;
    paintButtonContent(painter, context, bounds.inset(Surfaces::getPadding(context, surfaces.normal)), label, shownIcon, textColor, iconTint, content);
}

Widgets::ButtonParts Widgets::placeButtonContent(Context& context, const math::Rect& inner, std::string_view label, float iconSize, const ButtonContent& content) {
    const float spacing = context.getMetric(Theme::Metric::ContentSpacing);
    const float measured = label.empty() ? 0.0F : Typography::measure(context, Theme::Font::Button, label).x;
    const bool stacked = content.iconPlacement == IconPlacement::Top && iconSize > 0.0F;
    const float iconRoom = iconSize > 0.0F ? iconSize + (label.empty() ? 0.0F : spacing) : 0.0F;
    const float edge = getContentEdge(context, inner.width, stacked ? std::max(measured, iconSize) : measured + iconRoom);
    const float start = inner.x + edge;
    const float room = std::max(0.0F, inner.width - edge * 2.0F);
    ButtonParts parts;

    if (stacked) {
        const float lineHeight = label.empty() ? 0.0F : Typography::getLineHeight(context, Theme::Font::Button);
        const float gap = label.empty() ? 0.0F : spacing * 0.5F;
        const float top = std::floor(inner.getCenter().y - (iconSize + gap + lineHeight) * 0.5F);
        const float iconX = std::floor(Component::align(content.justify, start, room, iconSize));
        parts.icon = {iconX, top, iconSize, iconSize};

        if (!label.empty()) {
            const float labelWidth = std::min(measured, room);
            const float labelX = std::floor(Component::align(content.justify, start, room, labelWidth));
            parts.label = {labelX, top + iconSize + gap, labelWidth, lineHeight};
            parts.labelShown = true;
        }

        return parts;
    }

    // A label wider than its room wraps there, on lines that keep the alignment of the content.
    const float textRoom = std::max(0.0F, room - iconRoom);
    parts.wrapped = measured > textRoom && textRoom > 0.0F;
    const math::Vec2 singleLine{std::min(measured, textRoom), Typography::getLineHeight(context, Theme::Font::Button)};
    const math::Vec2 text = parts.wrapped ? Typography::measure(context, Theme::Font::Button, label, textRoom) : singleLine;
    const float contentWidth = iconSize + text.x + (iconSize > 0.0F && text.x > 0.0F ? spacing : 0.0F);
    float x = std::floor(Component::align(content.justify, start, room, contentWidth));
    if (iconSize > 0.0F) {
        parts.icon = {x, std::floor(inner.getCenter().y - iconSize * 0.5F), iconSize, iconSize};
        x += iconSize + spacing;
    }

    parts.label = parts.wrapped ? math::Rect{x, std::floor(inner.getCenter().y - text.y * 0.5F), text.x, text.y} : math::Rect{x, inner.y, text.x, inner.height};
    parts.labelShown = parts.wrapped || text.x > 0.0F;
    return parts;
}

void Widgets::paintButtonContent(Painter& painter, Context& context, const math::Rect& inner, std::string_view label, const graphics::Texture* icon, math::Color textColor, math::Color iconColor, const ButtonContent& content) {
    const float iconSize = icon != nullptr ? context.getMetric(Theme::Metric::IconSize) : 0.0F;
    const ButtonParts parts = placeButtonContent(context, inner, label, iconSize, content);
    if (iconSize > 0.0F) {
        painter.drawImage(*icon, context.mirror(parts.icon, inner), iconColor);
    }

    if (!parts.labelShown) {
        return;
    }

    const math::Rect labelBounds = context.mirror(parts.label, inner);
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

    const math::Rect bounds{0.0F, 0.0F, size.x, size.y};
    const math::Rect inner = bounds.inset(Surfaces::getPadding(context, getSurfaces(variant).normal));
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

math::Rect Widgets::placeChoiceLabel(Context& context, const math::Rect& bounds, float mark, std::string_view label) {
    const float spacing = context.getMetric(Theme::Metric::ContentSpacing);
    const float width = std::max(0.0F, bounds.width - mark - spacing);
    const float height = Typography::measure(context, Theme::Font::Body, label, width).y;
    return {bounds.x + mark + spacing, std::floor(bounds.getCenter().y - height * 0.5F), width, height};
}

void Widgets::paintChoiceLabel(Painter& painter, Context& context, const math::Rect& bounds, float mark, std::string_view label) {
    if (label.empty()) {
        return;
    }

    const math::Rect area = placeChoiceLabel(context, bounds, mark, label);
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

    const math::Rect area = placeChoiceLabel(context, {0.0F, 0.0F, size.x, size.y}, mark, label);
    return area.y + getParagraphBaseline(context, Theme::Font::Body, label, area.width);
}

void Widgets::paintCheckMark(Painter& painter, Context& context, const math::Rect& bounds, bool value, const InteractionState& state) {
    const float size = context.getMetric(Theme::Metric::ChoiceSize);
    const math::Rect box = context.mirror({bounds.x, std::floor(bounds.getCenter().y - size * 0.5F), size, size}, bounds);
    const Theme::Surface role = value ? Theme::Surface::CheckChecked : Theme::Surface::Check;
    math::Color fill = context.getColor(value ? Theme::Color::Accent : Theme::Color::Raised);
    if (state.has(InteractionState::State::Hovered)) {
        fill = mix(fill, context.getColor(Theme::Color::Hover));
    }

    const math::Color border = context.getColor(value ? Theme::Color::Accent : Theme::Color::BorderStrong);
    Surfaces::draw(painter, context, role, box, fill, border, context.getMetric(Theme::Metric::CheckRadius));

    if (value && context.getSurface(role) == nullptr) {
        const float padding = size * 0.22F;
        checkMark(painter, {box.x + padding, box.y + padding}, size - padding * 2.0F, context.getColor(Theme::Color::OnAccent));
    }
}

void Widgets::paintRadioMark(Painter& painter, Context& context, const math::Rect& bounds, bool selected, const InteractionState& state) {
    const float size = context.getMetric(Theme::Metric::ChoiceSize);
    const math::Rect circle = context.mirror({bounds.x, bounds.getCenter().y - size * 0.5F, size, size}, bounds);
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
        painter.drawShape({.bounds = math::Rect::fromCenter(circle.getCenter(), {dot * 2.0F, dot * 2.0F}), .radii = {dot, dot, dot, dot}, .color = context.getColor(Theme::Color::Accent)});
    }
}

math::Vec2 Widgets::measureToggle(Context& context, std::string_view label, float availableWidth) {
    return measureChoiceRow(context, label, context.getMetric(Theme::Metric::ToggleWidth), context.getMetric(Theme::Metric::ToggleHeight), availableWidth);
}

// The knob slides toward its side over the transition duration of the theme, and ImGui storage keeps where it was.
float Widgets::slideToggle(Context& context, ImGuiID item, bool value) {
    float& position = *ImGui::GetStateStorage()->GetFloatRef(item, value ? 1.0F : 0.0F);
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
void Widgets::paintToggleMark(Painter& painter, Context& context, const math::Rect& bounds, float eased, const InteractionState& state) {
    const bool pressed = state.has(InteractionState::State::Pressed);
    const float width = context.getMetric(Theme::Metric::ToggleWidth);
    const float height = context.getMetric(Theme::Metric::ToggleHeight);
    const math::Rect track = context.mirror({bounds.x, std::floor(bounds.getCenter().y - height * 0.5F), width, height}, bounds);
    std::optional<math::Color> layer;
    if (pressed) {
        layer = context.getColor(Theme::Color::Pressed);
    } else if (state.has(InteractionState::State::Hovered)) {
        layer = context.getColor(Theme::Color::Hover);
    }

    const math::Color off = layer ? mix(context.getColor(Theme::Color::Track), *layer) : context.getColor(Theme::Color::Track);
    const math::Color on = layer ? mix(context.getColor(Theme::Color::Accent), *layer) : context.getColor(Theme::Color::Accent);
    if (context.getSurface(Theme::Surface::Track) == nullptr && context.getSurface(Theme::Surface::TrackFill) == nullptr) {
        // Flat colors fade the on color into the track itself, so the edge of the track never shows a rim of its own color around a fill on top of it.
        Surfaces::draw(painter, context, Theme::Surface::Track, track, mix(off, on.withAlpha(on.a * eased)), std::nullopt, height * 0.5F);
    } else {
        Surfaces::draw(painter, context, Theme::Surface::Track, track, off, std::nullopt, height * 0.5F);

        if (eased > 0.0F) {
            const math::Rect groove = track.inset(Surfaces::getPadding(context, Theme::Surface::Track));
            painter.pushOpacity(eased);
            Surfaces::draw(painter, context, Theme::Surface::TrackFill, groove, on, std::nullopt, groove.height * 0.5F);
            painter.popOpacity();
        }
    }

    const float inset = std::min(context.getMetric(Theme::Metric::ToggleKnobInset), height * 0.5F);
    const float knob = height - inset * 2.0F;
    const math::Rect knobRect = context.mirror({track.x + inset + (width - knob - inset * 2.0F) * eased, track.y + inset, knob, knob}, track);
    const math::Color knobColor = context.getColor(Theme::Color::Knob);
    const math::Color knobFill = pressed ? mix(knobColor, context.getColor(Theme::Color::Pressed)) : knobColor;
    Surfaces::draw(painter, context, Theme::Surface::Knob, knobRect, knobFill, std::nullopt, knob * 0.5F);
}

Widgets::SliderInteraction Widgets::slider(Context& context, const math::Rect& bounds, double& value, double minimum, double maximum, double step) {
    ImGuiContext& imgui = *GImGui;
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    const ImGuiID id = ImGui::GetID("##slider");
    const ImRect box = ImGuiConverter::toImRect(bounds);
    const bool shown = ImGui::ItemAdd(box, id);
    context.takePointer(bounds);
    context.getFocus().addTarget(id, bounds);

    if (!shown) {
        return {};
    }

    // The pointer drags the knob the way ImGui's own slider does, while the focus moves it with left and right through the component.
    const bool hovered = ImGui::ItemHoverable(box, id, imgui.LastItemData.ItemFlags);
    const bool clicked = hovered && ImGui::IsMouseClicked(0, ImGuiInputFlags_None, id);
    if (clicked) {
        ImGui::SetKeyOwner(ImGuiKey_MouseLeft, id);
        ImGui::SetActiveID(id, window);

        if (context.getFocus().isFocusable()) {
            ImGui::SetFocusID(id, window);
        }

        ImGui::FocusWindow(window);
    }

    // A right-to-left slider grows toward the left, which ImGui drags as a reversed range. The step rounds the value below, so ImGui keeps every digit it drags to.
    const float knob = context.getMetric(Theme::Metric::SliderKnobSize);
    const bool reversed = context.isRightToLeft();
    ImGui::PushStyleVar(ImGuiStyleVar_GrabMinSize, knob);
    ImRect grab;
    const double before = value;
    ImGui::SliderBehavior(box, id, ImGuiDataType_Double, &value, reversed ? &maximum : &minimum, reversed ? &minimum : &maximum, "%.4f", ImGuiSliderFlags_NoInput | ImGuiSliderFlags_NoRoundToFormat, &grab);
    ImGui::PopStyleVar();

    if (GImGui->ActiveId == id) {
        context.keepDrag(id);
    }

    // Only a value the player moves lands on the step, so a value given off the step stays as it is until then.
    if (value != before) {
        value = snap(value, minimum, maximum, step);
    }

    showFocusRing(context, bounds, id, bounds.height * 0.5F);

    SliderInteraction result{.changed = value != before};
    result.state.set(InteractionState::State::Hovered, hovered);
    result.state.set(InteractionState::State::Pressed, imgui.ActiveId == id);
    if (Component* node = context.getDrawingNode()) {
        node->addPartState(id, result.state);
    }

    if (result.changed) {
        ImGui::MarkItemEdited(id);
    }

    return result;
}

void Widgets::paintSlider(Painter& painter, Context& context, const math::Rect& bounds, double value, double minimum, double maximum, const InteractionState& state) {
    const float knob = context.getMetric(Theme::Metric::SliderKnobSize);
    const float trackHeight = context.getMetric(Theme::Metric::SliderTrackHeight);
    const float span = maximum > minimum ? static_cast<float>((value - minimum) / (maximum - minimum)) : 0.0F;
    const math::Rect track{bounds.x + knob * 0.5F, std::floor(bounds.getCenter().y - trackHeight * 0.5F), bounds.width - knob, trackHeight};
    const math::Rect groove = track.inset(Surfaces::getPadding(context, Theme::Surface::Track));
    const math::Rect filled = context.mirror({groove.x, groove.y, groove.width * span, groove.height}, groove);
    Surfaces::draw(painter, context, Theme::Surface::Track, track, context.getColor(Theme::Color::BorderStrong), std::nullopt, trackHeight * 0.5F);
    Surfaces::draw(painter, context, Theme::Surface::TrackFill, filled, context.getColor(Theme::Color::Accent), std::nullopt, groove.height * 0.5F);

    const math::Rect knobRect = context.mirror({track.x + track.width * span - knob * 0.5F, std::floor(bounds.getCenter().y - knob * 0.5F), knob, knob}, track);
    const bool lit = state.has(InteractionState::State::Pressed) || state.has(InteractionState::State::Hovered);
    const math::Color knobColor = context.getColor(Theme::Color::OnAccent);
    const math::Color knobFill = lit ? mix(knobColor, context.getColor(Theme::Color::Pressed)) : knobColor;
    Surfaces::draw(painter, context, Theme::Surface::Knob, knobRect, knobFill, context.getColor(Theme::Color::Accent), knob * 0.5F);
}

double Widgets::snap(double value, double minimum, double maximum, double step) noexcept {
    if (step <= 0.0) {
        return std::clamp(value, minimum, maximum);
    }

    return std::clamp(minimum + std::round((value - minimum) / step) * step, minimum, maximum);
}

math::Rect Widgets::paintProgress(Painter& painter, Context& context, const math::Rect& bounds, float value, Tone tone) {
    const float amount = std::clamp(value, 0.0F, 1.0F);
    Surfaces::draw(painter, context, Theme::Surface::Track, bounds, context.getColor(Theme::Color::Border), std::nullopt, bounds.height * 0.5F);

    if (amount <= 0.0F) {
        return {};
    }

    // The fill stays inside the padding of the track surface, so a framed bar image keeps its frame visible.
    const math::Rect groove = bounds.inset(Surfaces::getPadding(context, Theme::Surface::Track));
    const float shortest = context.getSurface(Theme::Surface::TrackFill) != nullptr ? 0.0F : groove.height;
    const math::Rect filled = context.mirror({groove.x, groove.y, std::max(groove.width * amount, shortest), groove.height}, groove);
    const Theme::Color fill = getToneColors(tone == Tone::Neutral ? Tone::Accent : tone).fill;
    Surfaces::draw(painter, context, Theme::Surface::TrackFill, filled, context.getColor(fill), std::nullopt, groove.height * 0.5F);
    return filled;
}

// The stroke is a band along the edge of a circle that reaches half its width past the radius, cut to three quarters of a turn.
void Widgets::paintSpinner(Painter& painter, Context& context, math::Vec2 center, float radius, math::Color color) {
    constexpr float kArc = std::numbers::pi_v<float> * 1.5F;
    const auto start = static_cast<float>(std::fmod(context.getTime() * 6.0, 2.0 * std::numbers::pi));
    const float stroke = std::max(2.0F, radius * 0.2F);
    const float outer = radius + stroke * 0.5F;
    painter.drawShape({.bounds = math::Rect::fromCenter(center, {outer * 2.0F, outer * 2.0F}), .radii = {outer, outer, outer, outer}, .startAngle = start, .sweep = kArc, .color = math::Color::transparent(), .borderWidth = stroke, .borderColor = color});
}

// The mark is the corner of a rectangle turned by an eighth of a turn, whose border along two sides forms the two strokes, with the quarter of the rectangle around that corner kept. The short stroke runs a third of the size up and to the left of the corner and the long one twice as far up and to the right, the way ImGui draws its check mark.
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
    painter.drawShape({.bounds = math::Rect::fromCenter(corner - reach, extent), .rotation = kTurn, .sweep = std::numbers::pi_v<float> * 0.5F, .color = math::Color::transparent(), .borderWidth = stroke, .borderColor = color});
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
    painter.drawShape({.bounds = math::Rect::fromCenter(middle, {length, width}), .rotation = delta.getAngle(), .color = color});
}

void Widgets::cross(Painter& painter, math::Vec2 center, float arm, float width, math::Color color) {
    line(painter, {center.x - arm, center.y - arm}, {center.x + arm, center.y + arm}, width, color);
    line(painter, {center.x - arm, center.y + arm}, {center.x + arm, center.y - arm}, width, color);
}

bool Widgets::closeImage(Painter& painter, Context& context, const math::Rect& area, const InteractionState& state) {
    const Theme::Image* image = getStateImage(context, {Theme::Surface::Close, Theme::Surface::CloseHover, Theme::Surface::ClosePressed}, state);
    if (image == nullptr) {
        return false;
    }

    Surfaces::drawNineSlice(painter, context, *image, area, context.getColor(Theme::Color::Danger));
    return true;
}

ImGuiDir Widgets::mirror(const Context& context, ImGuiDir direction) noexcept {
    if (!context.isRightToLeft() || (direction != ImGuiDir_Left && direction != ImGuiDir_Right)) {
        return direction;
    }

    return direction == ImGuiDir_Left ? ImGuiDir_Right : ImGuiDir_Left;
}

int Widgets::getStep(const Context& context, FocusDirection direction) noexcept {
    return (direction == FocusDirection::Right) != context.isRightToLeft() ? 1 : -1;
}

// The chevron is two strokes with round ends that meet at the tip, a quarter of the size ahead of the center, and spread to the full size across it.
void Widgets::arrow(Painter& painter, Context& context, math::Vec2 center, float size, ImGuiDir direction, math::Color color) {
    constexpr float kPi = std::numbers::pi_v<float>;
    float pointing = 0.0F;
    if (direction == ImGuiDir_Down) {
        pointing = kPi * 0.5F;
    } else if (direction == ImGuiDir_Up) {
        pointing = -kPi * 0.5F;
    } else if (direction == ImGuiDir_Left) {
        pointing = kPi;
    }

    const math::Vec2 ahead = math::Vec2::fromAngle(pointing, size * 0.25F);
    const math::Vec2 across = math::Vec2::fromAngle(pointing + kPi * 0.5F, size * 0.5F);
    const math::Vec2 tip = center + ahead;
    const float thickness = std::max(context.getMetric(Theme::Metric::StrokeWidth), size * 0.16F);
    for (const math::Vec2 end : {center - ahead + across, center - ahead - across}) {
        const math::Vec2 arm = tip - end;
        const float half = thickness * 0.5F;
        painter.drawShape({.bounds = math::Rect::fromCenter((tip + end) * 0.5F, {arm.getLength() + thickness, thickness}), .radii = {half, half, half, half}, .rotation = arm.getAngle(), .color = color});
    }
}

} // namespace haylen::ui
