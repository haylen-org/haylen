#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>

#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/text/Layout.hpp"

namespace haylen::ui {

// Writes a text as screen readers move through it, its characters, words and lines with the selection counted among the characters, from the layouts of its paragraphs in the order they show. The runs belong to the caller, which reuses their storage, and the positions of the text count code points.
class ReaderText final {
  public:
    // Starts the runs of a text whose selection goes from the position `from` to `to`, where a position before the first character or after the last one written stands at that end.
    ReaderText(platform::AccessibilityElement::TextRuns& target, std::size_t from, std::size_t to) noexcept;

    // Writes the line feed at a position, and the text of a paragraph from the position `begin` on.
    void addBreak(std::size_t position);
    void addParagraph(const text::Layout& layout, std::string_view text, std::size_t begin);

    // Ends the runs once every paragraph is written.
    void finish() noexcept;

    // The bytes that the characters of the runs before `character` take, which is the whole text past the last one.
    [[nodiscard]] static std::size_t countBytes(const platform::AccessibilityElement::TextRuns& runs, std::size_t character) noexcept;

  private:
    static constexpr std::uint32_t kUnset = std::numeric_limits<std::uint32_t>::max();

    // Places the ends of the selection that a position reaches at a character.
    void place(std::size_t position, std::uint32_t character) noexcept;

    platform::AccessibilityElement::TextRuns& runs;
    std::size_t selectionStart;
    std::size_t selectionEnd;
    std::uint32_t written = 0;
    bool afterSpace = true;
};

} // namespace haylen::ui
