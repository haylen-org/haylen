#pragma once

#include <limits>
#include <optional>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/Backend.hpp"

namespace haylen::ui {

class Context;

// The fade of an area that scrolls: along each edge where content continues past the area, the content fades out to transparent over the theme metric `scrollFade`, so whatever lies below it shows through and the player sees that the area has more. A fade grows in as the content moves away from its end and is gone once the content rests at that end.
class ScrollFade final {
  public:
    // The rows of an area along its axis as they show, or its columns when it scrolls sideways, which tell where its fades end. An edge that falls between two rows has nothing on it to fade, so its fade ends with the row before the gap instead, and it moves back to the edge as the next row comes in, without a jump.
    class Rows final {
      public:
        Rows(const math::Rect2D& area, bool sideways) noexcept;

        // Adds a row by the rectangle it covers in the units of the area, whether or not it shows.
        void add(const math::Rect2D& row) noexcept;

        // Returns the area with each edge moved to the row next to it, by no more than the length of the fade.
        [[nodiscard]] math::Rect2D getFadedArea(Context& context) const;

        // Returns how far a row lies from an edge of the area where the fade of the edge ends before it, so the row shows whole.
        [[nodiscard]] float getRoom(Context& context) const;

      private:
        // How far an edge moves back over a gap of a length, whose near end lies `inside` before the edge.
        [[nodiscard]] static float getShift(float gap, float inside, float length) noexcept;

        math::Rect2D box;
        bool horizontal;
        float start;
        float end;

        // The end of the last row that ends before the start of the area, or crosses it, the start of the first row after that, the end of the last row that ends in the area, and the start of the first row past that.
        float passed = -std::numeric_limits<float>::infinity();
        float first = std::numeric_limits<float>::infinity();
        float last = -std::numeric_limits<float>::infinity();
        float next = std::numeric_limits<float>::infinity();
    };

    // Fades what the window being built draws until `end` over the box of the content, where `before` is how far the content continues past its top or left edge and `after` past its bottom or right edge. Returns whether it faded anything, which only then needs `end`, so content that rests at both ends costs nothing.
    [[nodiscard]] static bool begin(Context& context, const math::Rect2D& box, bool horizontal, double before, double after);
    static void end(Context& context);

    // Returns the fade that `begin` starts, as it lies on the screen, for content whose parts fade in different ways, or nothing while the content rests at both ends.
    [[nodiscard]] static std::optional<Backend::Fade> place(Context& context, const math::Rect2D& box, bool horizontal, double before, double after);

    // Returns how much of the box along its axis an edge fades.
    [[nodiscard]] static float getLength(Context& context, const math::Rect2D& box, bool horizontal);

    // Returns the fade of the edges of the box in its own units for content that continues `before` its top or left edge and `after` its bottom or right edge, or nothing while the content rests at both ends, for a fade that a painter records.
    [[nodiscard]] static std::optional<graphics2d::Renderer2D::Fade> getEdges(Context& context, const math::Rect2D& box, bool horizontal, double before, double after);

    // Returns whether two fades that a look keeps fade the same edges as strongly, so the look paints again only when one changed.
    [[nodiscard]] static bool isSame(const std::optional<graphics2d::Renderer2D::Fade>& first, const std::optional<graphics2d::Renderer2D::Fade>& second) noexcept;
};

} // namespace haylen::ui
