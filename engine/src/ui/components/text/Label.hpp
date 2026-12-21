#pragma once

#include <optional>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/Gradient.hpp"
#include "haylen/ui/Alignment.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

class Label final : public Component {
  public:
    static void describe(KindBuilder<Label>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

  protected:
    [[nodiscard]] Alignment getDefaultAlignment() const noexcept override {
        return Alignment::Start;
    }

    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;

  private:
    TextValue text;
    Theme::Font font = Theme::Font::Body;
    std::optional<Theme::Color> color;
    Alignment textAlign = Alignment::Start;
    bool wrap = true;
    std::optional<math::Color> outline;
    float outlineWidth = 2.0F;
    std::optional<text::Gradient> gradient;

    // A label draws wrapped lines taller than its bounds, or a text that does not wrap wider than them, smaller, down to this share of its font size, and a text that does not wrap and still does not fit ends with an ellipsis.
    float minScale = 1.0F;
};

} // namespace haylen::ui
