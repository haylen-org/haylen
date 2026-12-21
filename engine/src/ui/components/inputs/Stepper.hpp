#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/components/ChoiceItem.hpp"

namespace haylen::ui {

// A value between two arrows that step it, a number or one of a list of options, the way console settings pick a difficulty. Left and right step it while it has the focus, and accept or a tap on the value moves to the next one.
class Stepper final : public Component {
  public:
    // The number that the person stepped a stepper without options to.
    struct Changed {
        static constexpr std::string_view kName = "change";

        double value = 0.0;

        static void describe(core::TypeBuilder<Changed>& type) {
            type.name("StepperChanged").category(core::TypeDescriptor::Category::Event).field<&Changed::value>("value");
        }
    };

    // The id of the option that the person stepped a stepper with options to.
    struct Picked {
        static constexpr std::string_view kName = "change";

        std::string value;

        static void describe(core::TypeBuilder<Picked>& type) {
            type.name("StepperPicked").category(core::TypeDescriptor::Category::Event).field<&Picked::value>("value");
        }
    };

    static void describe(KindBuilder<Stepper>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;
    [[nodiscard]] bool usesFocusDirection(FocusDirection direction) const noexcept override {
        return direction == FocusDirection::Left || direction == FocusDirection::Right;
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
    void readItems(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeItems(std::string_view name) const;
    // The squares of the arrows at the start and the end of the control.
    struct Arrows {
        math::Rect2D previous;
        math::Rect2D next;
    };

    [[nodiscard]] static Arrows placeArrows(const Context& context, const math::Rect2D& bounds);

    [[nodiscard]] std::string_view getShownText(Context& context) const;
    [[nodiscard]] bool canStep(int direction) const;
    void step(Context& context, int direction);

    double value = 0.0;
    double minimum = 0.0;
    double maximum = 10.0;
    double increment = 1.0;
    int decimals = 0;
    bool wrap = false;
    std::vector<ChoiceItem> items;
    std::string selected;
    InteractionState previousState;
    InteractionState nextState;
};

} // namespace haylen::ui
