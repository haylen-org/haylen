#pragma once

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

// A bar filled up to a value between 0 and 1. Textured themes draw it with their track images, which suits health and loading bars.
class Progress final : public Component {
  public:
    static void describe(KindBuilder<Progress>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

  protected:
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void writeDefaultStyle(Context& context, ComponentStyle& style) const override;

  private:
    float value = 0.0F;
    Widgets::Tone tone = Widgets::Tone::Accent;
    TextValue text;
};

} // namespace haylen::ui
