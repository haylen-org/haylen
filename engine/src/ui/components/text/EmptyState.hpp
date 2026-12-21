#pragma once

#include <string>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

// A friendly placeholder for a view with nothing to show yet, with an optional picture, title and message.
class EmptyState final : public Component {
  public:
    static void describe(KindBuilder<EmptyState>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

  protected:
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;

  private:
    std::string image;
    TextValue title;
    TextValue message;
    float imageSize = 128.0F;
};

} // namespace haylen::ui
