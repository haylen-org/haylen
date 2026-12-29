#pragma once

#include <cstddef>
#include <vector>

#include "haylen/text/ChangeSet.hpp"
#include "haylen/text/Document.hpp"
#include "haylen/text/LineDiff.hpp"

namespace haylen::text {

// Carries the hunks of a comparison through an edit of the document after, so an editor shows them at once while the documents compare again in the background. The lines that the edit reaches count as changed, joined with the hunks they touch, and the hunks after them move with their lines, so the hunks still turn the document before into the edited one, with more changes than a new comparison may find.
class HunkMapper final {
  public:
    // Takes the changes of the document that the hunks lead to, as it was before them.
    static void edit(std::vector<LineDiff::Hunk>& hunks, const ChangeSet& changes, const Document& after);

  private:
    // Replaces the lines from `first` to before `end` with as many and `added` more or, when negative, fewer.
    static void replaceLines(std::vector<LineDiff::Hunk>& hunks, std::size_t first, std::size_t end, std::ptrdiff_t added);
};

} // namespace haylen::text
