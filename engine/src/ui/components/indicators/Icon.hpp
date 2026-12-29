#pragma once

#include <optional>
#include <string>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Alignment.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

// A small square picture, such as an item or resource icon, tinted by a theme color when one is given.
class Icon final : public Component {
  public:
    static void describe(KindBuilder<Icon>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

  protected:
    [[nodiscard]] Alignment getDefaultAlignment() const noexcept override {
        return Alignment::Start;
    }

    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;

  private:
    std::string image;
    std::optional<float> size;
    std::optional<Theme::Color> color;
};

} // namespace haylen::ui
