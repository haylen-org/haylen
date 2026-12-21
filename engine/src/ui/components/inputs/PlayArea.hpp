#pragma once

#include <optional>

#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

// The part of a GUI where the game shows, as a place the focus can go. While it has the focus, the directions, accept and menu reach the action map instead of the UI, and it never takes the pointer, so clicks and touches on it reach the game too. A play area with a radius rounds its focus ring and covers the corners of the game outside its curve with the color around it, since the game draws below every GUI.
class PlayArea final : public Component {
  public:
    static void describe(KindBuilder<PlayArea>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;
    [[nodiscard]] GestureInterest getGestureInterest(const PointerEvent& down) const override;

  protected:
    [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
    }
    [[nodiscard]] math::Vec2 measureContent(LayoutContext&, const Constraints&) override {
        return {};
    }
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;

  private:
    static constexpr float kMaxRadius = 10000.0F;

    float radius = 0.0F;
    std::optional<math::Color> cornerColor;
};

} // namespace haylen::ui
