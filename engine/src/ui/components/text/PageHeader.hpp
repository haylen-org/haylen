#pragma once

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Alignment.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

// A page title with an optional caption, drawn on the `banner` surface when `banner` is set, such as a ribbon in a textured theme.
class PageHeader final : public Component {
  public:
    static void describe(KindBuilder<PageHeader>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

  protected:
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;

  private:
    [[nodiscard]] math::Insets getInsets(Context& context) const;

    TextValue title;
    TextValue caption;
    bool banner = false;
    Alignment textAlign = Alignment::Start;
};

} // namespace haylen::ui
