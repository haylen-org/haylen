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

namespace haylen::ui {

// The text of a field as it shows, shaped and ordered for display, and where its caret goes. Positions are code points of the text, the caret stops between characters, a letter with its marks or the letters a ligature joins, and points are relative to the top-left of the text block. Right-to-left runs place the caret on the side a character starts, and the caret moves on screen, so the right arrow always moves it right.
class TextFieldLayout final {
  public:
    // The layout reads the code points of its text from storage that outlives it.
    TextFieldLayout(std::shared_ptr<const text::Layout> laid, std::u32string_view codePoints);

    [[nodiscard]] const text::Layout& getLayout() const noexcept {
        return *layout;
    }

    // Returns the caret at a position as a line from the top to the bottom of its line.
    [[nodiscard]] math::Rect2D getCaret(std::size_t position) const;

    // Returns the second caret of a position where the direction of the text changes, at the end of the character before it, which stands apart from the caret where the next character starts, or nothing where both stand together.
    [[nodiscard]] std::optional<math::Rect2D> getSplitCaret(std::size_t position) const;

    // Returns the position whose caret stands nearest to a point.
    [[nodiscard]] std::size_t hitTest(math::Vec2 point) const;

    // Returns the position the caret reaches one character to the left or right on screen, or at the other end of the line before or after when it leaves its line.
    [[nodiscard]] std::size_t moveAcross(std::size_t position, bool right) const;

    // Returns the position on the line above or below whose caret stands nearest to the one of the position.
    [[nodiscard]] std::size_t moveAlong(std::size_t position, bool down) const;

    // Appends the boxes a selection covers on screen to storage that the caller reuses, one per run of neighbouring characters, which is several when it crosses lines or directions.
    void getSelection(std::size_t begin, std::size_t end, std::vector<math::Rect2D>& boxes) const;

    // Returns the word around a position, the run of characters between spaces.
    [[nodiscard]] std::pair<std::size_t, std::size_t> getWord(std::size_t position) const;

  private:
    [[nodiscard]] std::size_t findLine(std::size_t position) const;
    [[nodiscard]] float getCaretX(const text::Layout::Line& line, std::size_t position) const;
    [[nodiscard]] std::size_t hitLine(const text::Layout::Line& line, float x) const;

    std::shared_ptr<const text::Layout> layout;
    std::u32string_view content;
};

} // namespace haylen::ui
