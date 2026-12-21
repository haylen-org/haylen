#pragma once

#include <optional>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Alignment.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

class BusyIndicator final : public Component {
  public:
    static void describe(KindBuilder<BusyIndicator>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

  protected:
    [[nodiscard]] Alignment getDefaultAlignment() const noexcept override {
        return Alignment::Center;
    }

    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;

  private:
    float size = 48.0F;
    std::optional<Theme::Color> color;
};

} // namespace haylen::ui
