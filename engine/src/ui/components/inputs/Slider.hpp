#pragma once

#include <string_view>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

class Slider final : public Component {
  public:
    // The value that the person moved the slider to.
    struct Changed {
        static constexpr std::string_view kName = "change";

        double value = 0.0;

        static void describe(core::TypeBuilder<Changed>& type) {
            type.name("SliderChanged").category(core::TypeDescriptor::Category::Event).field<&Changed::value>("value");
        }
    };

    static void describe(KindBuilder<Slider>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;
    [[nodiscard]] bool usesFocusDirection(FocusDirection direction) const noexcept override {
        return direction == FocusDirection::Left || direction == FocusDirection::Right;
    }

    [[nodiscard]] bool answersAccept() const noexcept override {
        return true;
    }

  protected:
    [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
    }

    void completeProperties(const PropertyReader& reader) override;
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;
    void writeDefaultStyle(Context& context, ComponentStyle& style) const override;

  private:
    // Left and right move a slider without a step by a twentieth of its range.
    static constexpr double kFocusSteps = 20.0;

    [[nodiscard]] float getValueWidth(Context& context) const;
    [[nodiscard]] math::Rect2D getTrack(Context& context, const math::Rect2D& bounds) const;

    double value = 0.0;
    double minimum = 0.0;
    double maximum = 1.0;
    double step = 0.0;
    bool showValue = false;
    int decimals = 2;
};

} // namespace haylen::ui
