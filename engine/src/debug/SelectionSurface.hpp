#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/input/GestureInterest.hpp"
#include "haylen/ui/input/PointerCoverage.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::debug {

// The node of the GUI of the pick on the screen that covers the safe area under the windows of the debug tools: it claims every pointer that goes down on it through the gesture arena, so the press reaches the selection instead of the app, and paints the outline and the gizmo of the selection that `SelectionOverlay` hands it, in UI coordinates. It is a play area of the focus navigation, which the focus reaches from the controls like the play area of a game, so while it holds the focus the keys, the gamepad and the remote aim, pick and steer the gizmo instead of moving the focus.
class SelectionSurface final : public ui::Component {
  public:
    // The kind that the debug plugin registers in the UI of a development run, which the GUI of the pick names.
    static constexpr std::string_view kKind = "debugSelectionSurface";

    // What the surface paints: lines through points, filled polygons and discs, with their points in one list, so a frame that hands the same marks allocates nothing.
    class Marks final {
      public:
        void clear() noexcept;
        void addLine(std::span<const math::Vec2> through, float width, math::Color color, bool closed);
        void addPolygon(std::span<const math::Vec2> corners, math::Color color);
        void addDisc(math::Vec2 center, float radius, math::Color color);

        friend bool operator==(const Marks&, const Marks&) = default;

      private:
        friend class SelectionSurface;

        struct Mark {
            enum class Shape : std::uint8_t {
                Line,
                ClosedLine,
                Polygon,
                Disc,
            };

            Shape shape = Shape::Line;
            std::uint32_t first = 0;
            std::uint32_t count = 0;

            // The width of a line or the radius of a disc.
            float size = 0.0F;
            math::Color color;

            friend bool operator==(const Mark&, const Mark&) = default;
        };

        void add(Mark::Shape shape, std::span<const math::Vec2> through, float size, math::Color color);

        std::vector<math::Vec2> points;
        std::vector<Mark> marks;
    };

    static void describe(ui::KindBuilder<SelectionSurface>& builder) {
        builder.name("DebugSelectionSurface");
    }

    // Shows the marks from the next frame, and records the paint again only when they changed.
    void show(const Marks& next);

    [[nodiscard]] ui::PointerCoverage getPointerCoverage() const noexcept override {
        return ui::PointerCoverage::Take;
    }
    [[nodiscard]] ui::GestureInterest getGestureInterest(const ui::PointerEvent&) const override {
        return {.claim = true};
    }
    [[nodiscard]] bool describeAccessibility(ui::Context& context, platform::AccessibilityElement& element) const override;

    // Whether the surface held the focus when it last drew.
    [[nodiscard]] bool hasFocus() const noexcept {
        return focused;
    }

  protected:
    [[nodiscard]] math::Vec2 measureContent(ui::LayoutContext&, const ui::Constraints&) override {
        return {};
    }
    [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
    }
    void render(ui::Context& context, const math::Rect2D& bounds) override;
    void paint(ui::PaintContext& paintContext, ui::Painter& painter) override;

  private:
    Marks shown;
    bool focused = false;

    // The points of the marks in the coordinates of the layout, which keep their storage from one recording to the next.
    std::vector<math::Vec2> placed;
};

} // namespace haylen::debug
