#pragma once

#include <string>

#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Alignment.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/IconColor.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

// The text, icon with its tint and placement, the place of the content and the variant every button-like kind shares.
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
        builder.template choice<Widgets::kButtonVariants, &ButtonBase::variant>("variant", {.invalidation = Invalidation::kLayout, .flags = inspected});
        builder.template choice<Widgets::kIconPlacements, &ButtonBase::content, &Widgets::ButtonContent::iconPlacement>("iconPlacement", {.invalidation = Invalidation::kLayout, .flags = inspected});
        builder.template choice<Typography::kAlignments, &ButtonBase::content, &Widgets::ButtonContent::justify>("justify", {.invalidation = Invalidation::kLayout, .flags = inspected});
    }

    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;

    // Runs the item of the button and returns whether the person pressed it, which plays the press sound.
    [[nodiscard]] bool pressButton(Context& context, const math::Rect& bounds);

    // The label and the icon paint with the node, and the surface, which follows the pointer and the presses, paints as its highlight.
    void paint(PaintContext& paintContext, Painter& painter) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;
    [[nodiscard]] bool isPaintInteractive() const noexcept override {
        return variant == Widgets::ButtonVariant::Link;
    }

    // A kind that shows a checked state, such as a toggle button, paints its surface checked.
    [[nodiscard]] virtual bool isButtonChecked() const noexcept {
        return false;
    }

  private:
    void readIconColor(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeIconColor(std::string_view name) const;

    TextValue text;
    std::string icon;
    IconColor iconColor;
    Widgets::ButtonVariant variant = Widgets::ButtonVariant::Default;
    Widgets::ButtonContent content;
};

} // namespace haylen::ui
