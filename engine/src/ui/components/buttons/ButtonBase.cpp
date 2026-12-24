#include "ui/components/buttons/ButtonBase.hpp"

#include <algorithm>
#include <array>
#include <initializer_list>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "haylen/ui/style/Corners.hpp"
#include "haylen/ui/style/Paint.hpp"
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
    const std::string_view label = context.getText(getLabel());
    const Widgets::ButtonVariant variant = getButtonVariant();
    const math::Vec2 size = Widgets::measureButton(context, label, !icon.empty(), variant, content, constraints.getAvailableWidth());
    if (const std::optional<float> firstLine = Widgets::getButtonBaseline(context, size, label, !icon.empty(), variant, content)) {
        reportBaseline(*firstLine);
    }

    return size;
}

bool ButtonBase::pressButton(Context& context) {
    const Widgets::Interaction state = Widgets::interact(context, getBounds(), context.getMetric(Theme::Metric::ControlRadius));
    const bool clicked = state.clicked;

    if (takeFocusRequest()) {
        Widgets::focusItem(context, state.id, state.bounds);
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
    const math::Color textColor = getStyle().getNode().textColor.value_or(context.getColor(Theme::Color::Text));
    Widgets::paintButtonLabel(painter, context, paintContext.getContent(), context.getText(getLabel()), icon.empty() ? nullptr : &iconTexture, getButtonVariant(), iconColor, content, getInteraction(), textColor);
}

Widgets::ButtonVariant ButtonBase::getButtonVariant() const noexcept {
    const std::string_view name = getVariant();
    const auto found = std::ranges::find_if(core::EnumNames<Widgets::ButtonVariant>::kNames, [name](const auto& choice) { return choice.first == name; });
    return found != core::EnumNames<Widgets::ButtonVariant>::kNames.end() ? found->second : Widgets::ButtonVariant::Default;
}

void ButtonBase::writeDefaultStyle(Context& context, ComponentStyle& style) const {
    Component::writeDefaultStyle(context, style);
    PartStyle& node = style.getNode();
    const Widgets::ButtonVariant variant = getButtonVariant();
    if (variant == Widgets::ButtonVariant::Link) {
        node.getBase().text.color = Theme::Color::AccentText;
        node.getBlock(StyleKey::of(InteractionState::State::Hovered)).text.color = Theme::Color::AccentHover;
        return;
    }

    node.getBase().box.radius = Corners::all(context.getMetric(Theme::Metric::ControlRadius));
    const Widgets::SurfaceSet surfaces = Widgets::getSurfaces(variant);

    // A filled variant takes the fill of each state, and the others mix the overlay of the state over their fill, which tints the image of the theme. A toolbar or icon button that is checked fills with the selection, which also paints over the image, since an image that does not colorize shows no tint.
    if (variant == Widgets::ButtonVariant::Primary || variant == Widgets::ButtonVariant::Destructive) {
        const bool primary = variant == Widgets::ButtonVariant::Primary;
        const Paint rest(primary ? Theme::Color::Accent : Theme::Color::Danger);
        const Paint hover(primary ? Theme::Color::AccentHover : Theme::Color::DangerHover);
        const Paint held(primary ? Theme::Color::AccentStrong : Theme::Color::DangerStrong);
        writeStates(node, {}, surfaces, {rest, hover, held}, false, std::nullopt);
        node.getBase().text.color = primary ? Theme::Color::OnAccent : Theme::Color::OnDanger;
        return;
    }

    if (variant == Widgets::ButtonVariant::Toolbar || variant == Widgets::ButtonVariant::Icon) {
        const Paint clear(math::Color::transparent());
        const Paint selected(Theme::Color::Selection);
        writeStates(node, {}, surfaces, {clear, clear, clear}, true, std::nullopt);
        writeStates(node, StyleKey::of(InteractionState::State::Checked), surfaces, {selected, selected, selected}, true, selected);
        return;
    }

    const Paint raised(Theme::Color::Raised);
    writeStates(node, {}, surfaces, {raised, raised, raised}, true, std::nullopt);
    node.getBase().box.border.setAll({.width = context.getMetric(Theme::Metric::BorderWidth), .color = Paint(Theme::Color::Border)});
}

// A press shows over a hover, and the image of a state that the theme leaves out falls back to the image of the state under it.
void ButtonBase::writeStates(PartStyle& node, StyleKey states, const Widgets::SurfaceSet& surfaces, const std::array<Paint, 3>& fills, bool overlaid, const std::optional<Paint>& cover) {
    const StyleKey hovered = states | StyleKey::of(InteractionState::State::Hovered);
    const StyleKey pressed = states | StyleKey::of(InteractionState::State::Pressed);
    const std::optional<Theme::Color> hover = overlaid ? std::optional(Theme::Color::Hover) : std::nullopt;
    const std::optional<Theme::Color> press = overlaid ? std::optional(Theme::Color::Pressed) : std::nullopt;
    writeBackground(node, states, {surfaces.normal}, fills[0], std::nullopt, cover);
    writeBackground(node, hovered, {surfaces.normal, surfaces.hover}, fills[1], hover, cover);
    writeBackground(node, pressed, {surfaces.normal, surfaces.pressed}, fills[2], press, cover);
    writeBackground(node, hovered | pressed, {surfaces.normal, surfaces.hover, surfaces.pressed}, fills[2], press, cover);
}

void ButtonBase::writeBackground(PartStyle& node, StyleKey states, std::initializer_list<Theme::Surface> surfaces, const Paint& fill, std::optional<Theme::Color> overlay, const std::optional<Paint>& cover) {
    std::vector<Paint> layers;
    layers.reserve(surfaces.size() + 3);
    layers.push_back(fill);
    if (overlay) {
        layers.emplace_back(*overlay);
    }

    for (const Theme::Surface surface : surfaces) {
        layers.emplace_back(surface);
    }

    if (cover) {
        layers.push_back(*cover);
    }

    StyleBlock& block = states.isEmpty() ? node.getBase() : node.getBlock(states);
    block.box.background = std::move(layers);
}

bool ButtonBase::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Button;
    element.label.assign(context.getText(getLabel()));
    element.actions = platform::AccessibilityElement::Activate;
    return true;
}

} // namespace haylen::ui
