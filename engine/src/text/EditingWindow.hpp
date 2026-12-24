#pragma once

#include <cstddef>
#include <string_view>

#include "haylen/text/ChangeSet.hpp"
#include "haylen/text/Document.hpp"

namespace haylen::text {

// The part of a document that a field hands the native text input of the platform: the whole paragraphs around the selection while they fit a bound, so a long document never crosses the boundary of the platform whole, and a paragraph longer than the bound cut around the selection at the starts of characters. The platform edits the window, and the change it made maps back into the document. Offsets are bytes of the document.
class EditingWindow final {
  public:
    // The most code points a window holds, unless the selection alone is longer.
    static constexpr std::size_t kMaxCodePoints = 4096;

    EditingWindow() = default;
    EditingWindow(std::size_t from, std::size_t to) noexcept : begin(from), end(to) {}

    // Finds the window around a selection from `from` to `to`.
    [[nodiscard]] static EditingWindow find(const Document& document, std::size_t from, std::size_t to, std::size_t limit = kMaxCodePoints);

    [[nodiscard]] std::size_t getBegin() const noexcept {
        return begin;
    }
    [[nodiscard]] std::size_t getEnd() const noexcept {
        return end;
    }

    // The change that turns the text of the window into the text the platform reports for it, which keeps the longest common start and end of both, so an edit of one character changes one character of the document.
    [[nodiscard]] ChangeSet::Change diff(const Document& document, std::string_view edited) const;

    [[nodiscard]] bool operator==(const EditingWindow&) const noexcept = default;

  private:
    // The code points between two byte offsets.
    [[nodiscard]] static std::size_t measure(const Document& document, std::size_t first, std::size_t last);

    // Moves a byte offset to the start of the character it lies in.
    [[nodiscard]] static std::size_t toBoundary(const Document& document, std::size_t offset);

    std::size_t begin = 0;
    std::size_t end = 0;
};

} // namespace haylen::text
