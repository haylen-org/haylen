#pragma once

#include <string_view>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

// A track with two knobs that pick a range, such as a price filter. The pointer drags the nearer knob. With the focus, left and right move the active knob and accept switches to the other one.
class RangeSlider final : public Component {
  public:
    // The range that the person moved the knobs to.
    struct Changed {
        static constexpr std::string_view kName = "change";

        double low = 0.0;
        double high = 0.0;

        static void describe(core::TypeBuilder<Changed>& type) {
            type.name("RangeSliderChanged").category(core::TypeDescriptor::Category::Event).field<&Changed::low>("low").field<&Changed::high>("high");
        }
    };

    static void describe(KindBuilder<RangeSlider>& builder);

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

  private:
    // The part of the bounds that the knobs move in, the track between the centers of its end knobs and the width of the shown range.
    struct Parts {
        math::Rect2D area;
        math::Rect2D track;
        float label = 0.0F;
    };

    // Left and right move a range without a step by a twentieth of its span.
    static constexpr double kFocusSteps = 20.0;

    [[nodiscard]] Parts place(Context& context, const math::Rect2D& bounds) const;
    [[nodiscard]] float measureLabel(Context& context) const;
    [[nodiscard]] float toPosition(const Context& context, double amount, const math::Rect2D& track) const noexcept;
    [[nodiscard]] bool follow(Context& context, const math::Rect2D& bounds, const math::Rect2D& track);
    static void paintKnob(Painter& painter, Context& context, const math::Rect2D& bounds, float x, bool active, bool pressed);

    double low = 0.0;
    double high = 1.0;
    double minimum = 0.0;
    double maximum = 1.0;
    double step = 0.0;
    bool showValue = false;
    int decimals = 2;
    bool highActive = false;
    bool ringShown = false;
    bool held = false;

    // The part of the knobs in the frame being drawn, whether accept switched the knob it moves and whether a press or accept holds it.
    ItemStack::Id part = 0;
    math::Rect2D partBounds;
    bool switched = false;
    bool holding = false;
};

} // namespace haylen::ui
