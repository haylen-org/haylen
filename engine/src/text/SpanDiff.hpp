#pragma once

#include <cstddef>
#include <string_view>

#include "haylen/text/ChangeSet.hpp"
#include "haylen/text/Document.hpp"

namespace haylen::text {

// Finds the change that a native field of the platform made, which reports the whole text that it holds instead of what it changed.
class SpanDiff final {
  public:
    // The change that turns the text from `begin` to `end`, in bytes of the document, into the edited text. It keeps the longest common start and end of both, so an edit of one character changes one character of the document.
    [[nodiscard]] static ChangeSet::Change find(const Document& document, std::size_t begin, std::size_t end, std::string_view edited);

  private:
    // Moves a byte offset to the start of the character it lies in.
    [[nodiscard]] static std::size_t toBoundary(const Document& document, std::size_t offset);
};

} // namespace haylen::text
