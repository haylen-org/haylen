#pragma once

#include <optional>
#include <string>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

// A value between 0 and 1 drawn around a circle: a ring that fills clockwise, or with the variant `cooldown` a shade over a picture that shrinks as the value falls, like the cooldown of an ability.
class CircularProgress final : public Component {
  public:
    static void describe(KindBuilder<CircularProgress>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

  protected:
    [[nodiscard]] Alignment getDefaultAlignment() const noexcept override {
        return Alignment::Start;
    }

    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;

  private:
    // The side that the properties and the theme give the circle, and the font of its text, which follows that side and not the side that the text grew the circle to.
    [[nodiscard]] float getSide(Context& context) const;
    [[nodiscard]] float getThickness(Context& context) const;
    [[nodiscard]] static Theme::Font getFont(float side) noexcept;

    void paintRing(Painter& painter, Context& context, math::Vec2 center, float radius) const;
    void paintCooldown(Painter& painter, Context& context, math::Vec2 center, float radius) const;

    float value = 0.0F;
    std::optional<float> size;
    std::optional<float> thickness;
    Widgets::Tone tone = Widgets::Tone::Accent;
    TextValue text;
    std::string image;
};

} // namespace haylen::ui
