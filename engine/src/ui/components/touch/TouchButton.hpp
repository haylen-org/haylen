#pragma once

#include <string>
#include <string_view>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Alignment.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/components/touch/PointerTracker.hpp"

namespace haylen::ui {

// A virtual button of the action layer, held while a finger or the mouse presses it. It also reports press and release events.
class TouchButton final : public Component {
  public:
    // The press of the button by a finger or the mouse, which holds its virtual button.
    struct Pressed {
        static constexpr std::string_view kName = "press";

        static void describe(core::TypeBuilder<Pressed>& type) {
            type.name("TouchButtonPressed").category(core::TypeDescriptor::Category::Event);
        }
    };

    // The release of the button, which lets go of its virtual button.
    struct Released {
        static constexpr std::string_view kName = "release";

        static void describe(core::TypeBuilder<Released>& type) {
            type.name("TouchButtonReleased").category(core::TypeDescriptor::Category::Event);
        }
    };

    static void describe(KindBuilder<TouchButton>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

    // The button claims a finger that lands on it at once, and the mouse or a pen unless it shows only to touch. A button that takes sliding fingers also takes a pressed pointer that slides onto it and lets it go when it slides off.
    [[nodiscard]] PointerCoverage getPointerCoverage() const noexcept override {
        return PointerCoverage::Take;
    }
    [[nodiscard]] GestureInterest getGestureInterest(const PointerEvent& pointer) const override;
    void handlePointer(InputContext& input, const PointerEvent& event) override;

  protected:
    [[nodiscard]] Alignment getDefaultAlignment() const noexcept override {
        return Alignment::Start;
    }

    void completeProperties(const PropertyReader& reader) override;
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void drawingStopped(Context& context) override;
    void pressKept(const PointerState::Press& press) override;
    void pressLost(EventQueue& found) override;
    [[nodiscard]] bool reportsPresses() const noexcept override {
        return true;
    }

  private:
    static constexpr float kMinLabelScale = 0.5F;

    void paintLabel(Painter& painter, Context& context, const math::Rect2D& circle, std::string_view shown);

    std::string action;
    TextValue text;
    std::string image;
    float size = 120.0F;
    bool touchOnly = false;
    bool slideIn = false;
    bool down = false;
    bool showing = true;
    PointerTracker tracker;
};

} // namespace haylen::ui
