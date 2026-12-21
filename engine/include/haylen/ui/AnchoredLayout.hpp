#pragma once

#include <array>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/GuiAnchor.hpp"

namespace haylen::ui {

// Lays out a GUI that an anchor places, in UI units: its pivot on the point of its spot at the scale of the spot, kept inside the area of the spot within the safe area when the spot clamps it to the screen. A clamped GUI whose point lies inside that area only slides back inside it, and one whose point lies outside sits on the line from the middle of the area toward the point, as far out as the area lets it, with the arrow between its edge and the point. An area of the spot that lies wholly outside the safe area keeps the GUI inside itself.
class AnchoredLayout final {
  public:
    // The length in UI units of the arrow of a clamped GUI, from the edge of the GUI to its tip, which is also the room that the GUI keeps from the edge of its area for it.
    static constexpr float kArrowSize = 14.0F;

    // Where the GUI draws at its scale, the point it scales around, which is where its pivot lies, whether it slid along the edge toward a point outside its area, the angle in radians from the middle of the area toward the point, 0 to the right and growing clockwise, as rows grow down, and the corners of its arrow, the tip first.
    struct Result {
        math::Rect2D bounds{};
        math::Vec2 pivot{};
        bool clamped = false;
        float angle = 0.0F;
        std::array<math::Vec2, 3> arrow{};
    };

    // Lays out a GUI of the size it measures at a scale of 1.
    [[nodiscard]] static Result place(const GuiAnchor::Spot& spot, math::Vec2 size, const math::Rect2D& safe) noexcept;

  private:
    // The share of the arrow length that each half of its base spans.
    static constexpr float kArrowHalfBase = 0.6F;

    [[nodiscard]] static math::Rect2D getKeptArea(const GuiAnchor::Spot& spot, const math::Rect2D& safe) noexcept;
    [[nodiscard]] static Result slideInside(const math::Rect2D& bounds, math::Vec2 pivot, const math::Rect2D& kept) noexcept;
    [[nodiscard]] static Result slideAlongEdge(const GuiAnchor::Spot& spot, math::Vec2 size, const math::Rect2D& kept) noexcept;
};

} // namespace haylen::ui
