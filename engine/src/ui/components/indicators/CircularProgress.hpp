#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

// A value between 0 and 1 drawn around a circle: a ring that fills clockwise, or a shade over a picture that shrinks as the value falls, like the cooldown of an ability.
class CircularProgress final : public Component {
  public:
    static void describe(KindBuilder<CircularProgress>& builder);

    enum class Variant : std::uint8_t {
        Ring,
        Cooldown,
    };

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

  protected:
    [[nodiscard]] Alignment getDefaultAlignment() const noexcept override {
        return Alignment::Start;
    }

    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;

  private:
    static constexpr std::array<std::pair<std::string_view, Variant>, 2> kVariants{{
        {"ring", Variant::Ring},
        {"cooldown", Variant::Cooldown},
    }};

    void paintRing(Painter& painter, Context& context, math::Vec2 center, float radius) const;
    void paintCooldown(Painter& painter, Context& context, math::Vec2 center, float radius) const;

    float value = 0.0F;
    float size = 0.0F;
    float thickness = 0.0F;
    Variant variant = Variant::Ring;
    Widgets::Tone tone = Widgets::Tone::Accent;
    TextValue text;
    std::string image;
};

} // namespace haylen::ui
