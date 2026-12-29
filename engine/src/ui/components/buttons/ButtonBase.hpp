#pragma once

#include <array>
#include <initializer_list>
#include <optional>
#include <string>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Alignment.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "haylen/ui/style/ComponentStyle.hpp"
#include "haylen/ui/style/Paint.hpp"
#include "haylen/ui/style/PartStyle.hpp"
#include "haylen/ui/style/StyleKey.hpp"
#include "ui/IconColor.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

// The text, icon with its tint and placement and the place of the content every button-like kind shares, with the look of each variant of the theme, `default`, `primary`, `destructive`, `toolbar`, `icon` and `link`, where any other variant takes the default look and only the theme styles it.
class ButtonBase : public Component {
  public:
    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

  protected:
    [[nodiscard]] Alignment getDefaultAlignment() const noexcept override {
        return Alignment::Start;
    }
    [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
    }

    // Describes the properties every button-like kind shares, which the description of each such kind adds first.
    template <typename Kind> static void describeButton(KindBuilder<Kind>& builder) {
        const Invalidation measured = Invalidation::kLayout | Invalidation::kAccessibility;
        const core::TypeDescriptor::Flags inspected{.inspect = true};
        builder.template property<&ButtonBase::text>("text", {.invalidation = measured});
        builder.template property<&ButtonBase::icon>("icon", {.invalidation = measured, .flags = inspected});
        builder.template custom<&ButtonBase::readIconColor, &ButtonBase::writeIconColor>("iconColor", {.invalidation = Invalidation::kPaint});
        builder.template choice<&ButtonBase::content, &Widgets::ButtonContent::iconPlacement>("iconPlacement", {.invalidation = Invalidation::kLayout, .flags = inspected});
        builder.template choiceOf<Typography::kAlignments, &ButtonBase::content, &Widgets::ButtonContent::justify>("justify", {.invalidation = Invalidation::kLayout, .flags = inspected});
    }

    // The text that the button shows, which a kind whose text follows its state answers itself, and lays the button out again when it changes.
    [[nodiscard]] virtual const TextValue& getLabel() const noexcept {
        return text;
    }

    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;

    // Runs the item of the button over its whole box and returns how many quick clicks in one place the click of the person ends, or 0 without a click, which plays the press sound.
    [[nodiscard]] int pressButton(Context& context);

    // The label and the icon paint with the node over the box of its style, which follows the pointer and the presses.
    void paint(PaintContext& paintContext, Painter& painter) override;
    [[nodiscard]] bool isPaintInteractive() const noexcept override {
        return getButtonVariant() == Widgets::ButtonVariant::Link;
    }

    // The box and the text color of the variant for every state, from the surfaces, colors and metrics of the theme.
    void writeDefaultStyle(Context& context, ComponentStyle& style) const override;

  private:
    void readIconColor(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeIconColor(std::string_view name) const;
    [[nodiscard]] Widgets::ButtonVariant getButtonVariant() const noexcept;

    // Writes the backgrounds of a key and of its hovered, pressed and hovered pressed blocks, with the fills at rest, under the pointer and pressed, when overlaid the hover and press colors of the theme mixed over them, and the cover over the image of the theme in every state.
    static void writeStates(PartStyle& node, StyleKey states, const Widgets::SurfaceSet& surfaces, const std::array<Paint, 3>& fills, bool overlaid, const std::optional<Paint>& cover);

    // Writes the background of the block of a key: the fill with the overlay mixed over it, which fills the box or tints the image of the theme, the surfaces of the theme from the normal one up, where the last one that the theme has frames the box, and the cover that paints over that image.
    static void writeBackground(PartStyle& node, StyleKey states, std::initializer_list<Theme::Surface> surfaces, const Paint& fill, std::optional<Theme::Color> overlay, const std::optional<Paint>& cover);

    TextValue text;
    std::string icon;
    IconColor iconColor;
    Widgets::ButtonContent content;
};

} // namespace haylen::ui
