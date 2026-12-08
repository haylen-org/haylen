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
    [[nodiscard]] bool drawButton(Context& context, const math::Rect& bounds, bool checked = false);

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
