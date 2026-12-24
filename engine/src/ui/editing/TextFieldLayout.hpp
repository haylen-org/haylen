#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/Layout.hpp"
#include "text/CaretPlace.hpp"

namespace haylen::ui {

// The text of a field as it shows, shaped and ordered for display, and where its caret goes. Positions are code points of the text, the caret stops between characters, a letter with its marks or the letters a ligature joins, and points are relative to the top-left of the text block. Right-to-left runs place the caret on the side a character starts, and the caret moves on screen, so the right arrow always moves it right.
class TextFieldLayout final {
  public:
    // The layout reads the code points of its text from storage that outlives it.
    TextFieldLayout(std::shared_ptr<const text::Layout> laid, std::u32string_view codePoints);

    [[nodiscard]] const text::Layout& getLayout() const noexcept {
        return *layout;
    }

    // Returns the caret at a place as a line from the top to the bottom of its line.
    [[nodiscard]] math::Rect2D getCaret(text::CaretPlace place) const;

    // Returns the second caret of a place where the direction of the text changes, at the end of the character before it, which stands apart from the caret where the next character starts, or nothing where both stand together.
    [[nodiscard]] std::optional<math::Rect2D> getSplitCaret(text::CaretPlace place) const;

    // Returns the place whose caret stands nearest to a point, which past the end of a row that wraps is the end of that row.
    [[nodiscard]] text::CaretPlace hitTest(math::Vec2 point) const;

    // Returns the place the caret reaches one character to the left or right on screen. At the end of its line it goes to the start of the line after, and a wrap is one stop, the start of the row after it. A caret that no line follows keeps its place.
    [[nodiscard]] text::CaretPlace moveAcross(text::CaretPlace place, bool right) const;

    // Returns the place on the line above or below whose caret stands nearest to `x`.
    [[nodiscard]] text::CaretPlace moveAlong(text::CaretPlace place, bool down, float x) const;

    // Returns the start or the end of the line that shows the caret, in reading order.
    [[nodiscard]] text::CaretPlace getRowEdge(text::CaretPlace place, bool end) const;

    // Appends the boxes a selection covers on screen to storage that the caller reuses, one per run of neighbouring characters, which is several when it crosses lines or directions.
    void getSelection(std::size_t begin, std::size_t end, std::vector<math::Rect2D>& boxes) const;

    // Returns the word around a position, the run of characters between spaces.
    [[nodiscard]] std::pair<std::size_t, std::size_t> getWord(std::size_t position) const;

  private:
    [[nodiscard]] std::size_t findLine(text::CaretPlace place) const;

    // Whether the line wraps into the next one, so its end is the position where the next one starts.
    [[nodiscard]] bool isWrapped(std::size_t line) const noexcept;

    // The place on a line of a position that the line holds.
    [[nodiscard]] text::CaretPlace getPlace(std::size_t line, std::size_t position) const noexcept;
    [[nodiscard]] float getCaretX(const text::Layout::Line& line, std::size_t position) const;
    [[nodiscard]] std::size_t hitLine(const text::Layout::Line& line, float x) const;

    std::shared_ptr<const text::Layout> layout;
    std::u32string_view content;
};

} // namespace haylen::ui
