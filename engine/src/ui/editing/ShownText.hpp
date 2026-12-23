#pragma once

#include <cstddef>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "ui/editing/CaretPlace.hpp"

namespace haylen::ui {

// The text of an editor as it shows on screen, through which the caret moves by what the person sees: across the characters of a line in the order they show, and along the lines that a paragraph wraps into. Positions are code points of the document, and points are relative to the top-left of the text.
class ShownText {
  public:
    virtual ~ShownText() = default;

    // The caret at a place, as a line from the top to the bottom of its line.
    [[nodiscard]] virtual math::Rect2D getCaretBox(CaretPlace place) const = 0;
    [[nodiscard]] virtual CaretPlace hitTest(math::Vec2 point) const = 0;

    // Returns the place one character to the left or the right on screen, which leaves a paragraph for the next one in reading order at its end.
    [[nodiscard]] virtual CaretPlace moveAcross(CaretPlace place, bool right) const = 0;

    // Returns the place on the line above or below whose caret stands nearest to the one of the place.
    [[nodiscard]] virtual CaretPlace moveAlong(CaretPlace place, bool down) const = 0;

    // Returns the start or the end of the row that shows the caret, in reading order.
    [[nodiscard]] virtual CaretPlace getRowEdge(CaretPlace place, bool end) const = 0;

  protected:
    ShownText() = default;
    ShownText(const ShownText&) = default;
    ShownText(ShownText&&) = default;
    ShownText& operator=(const ShownText&) = default;
    ShownText& operator=(ShownText&&) = default;
};

} // namespace haylen::ui
