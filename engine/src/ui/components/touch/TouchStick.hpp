#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Alignment.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/components/touch/PointerTracker.hpp"

namespace haylen::ui {

// A virtual analog stick that sets a stick of the action layer. A fixed stick stays at the center of its area, a floating stick centers wherever the finger lands inside it, and a following stick also moves after a finger that leaves its ring.
class TouchStick final : public Component {
  public:
    enum class Mode : std::uint8_t {
        Fixed,
        Floating,
        Following,
    };

    static void describe(KindBuilder<TouchStick>& builder);

    // The stick claims a finger that lands on it at once, and the mouse or a pen unless it shows only to touch, so the pointer stays with it until it lifts, wherever it moves.
    [[nodiscard]] PointerCoverage getPointerCoverage() const noexcept override {
        return PointerCoverage::Take;
    }
    [[nodiscard]] GestureInterest getGestureInterest(const PointerEvent& down) const override;
    void handlePointer(InputContext& input, const PointerEvent& event) override;

  protected:
    [[nodiscard]] Alignment getDefaultAlignment() const noexcept override {
        return Alignment::Start;
    }

    void completeProperties(const PropertyReader& reader) override;
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;
    void drawingStopped(Context&) override;
    void pressKept(const PointerState::Press& press) override;

  private:
    // The ring and the knob as the stick shows them, in the coordinates of its layout.
    struct Pose {
        math::Vec2 center;
        math::Vec2 knob;
        bool pressed = false;
        bool showing = false;

        friend bool operator==(const Pose&, const Pose&) = default;
    };

    static constexpr float kKnobScale = 0.45F;

    [[nodiscard]] math::Vec2 placeCenter(const math::Rect2D& bounds, math::Vec2 pointer);
    void show(const Pose& value);
    void paintBase(Painter& painter, Context& context, math::Vec2 center, bool pressed) const;
    void paintKnob(Painter& painter, Context& context, math::Vec2 center, float knob, bool pressed) const;

    std::string action;
    float radius = 110.0F;
    float deadZone = 0.15F;
    Mode mode = Mode::Fixed;
    bool touchOnly = false;
    PointerTracker tracker;

    // The center of the ring while a finger holds the stick.
    std::optional<math::Vec2> held;
    Pose pose;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::TouchStick::Mode> : EnumTable<haylen::ui::TouchStick::Mode> {
    static constexpr std::array<Entry, 3> kNames{{
        {"fixed", Value::Fixed},
        {"floating", Value::Floating},
        {"following", Value::Following},
    }};
};

} // namespace haylen::core
