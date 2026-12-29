#include "text/HunkMapper.hpp"

#include <algorithm>
#include <iterator>

namespace haylen::text {

// The changes go from the last to the first, so the lines of each one still count from the document before every change.
void HunkMapper::edit(std::vector<LineDiff::Hunk>& hunks, const ChangeSet& changes, const Document& after) {
    const std::vector<ChangeSet::Change>& list = changes.getChanges();
    for (auto change = list.rbegin(); change != list.rend(); ++change) {
        const std::size_t first = after.getLineOf(change->from);
        const std::size_t last = after.getLineOf(change->to);
        const std::ptrdiff_t feeds = std::ranges::count(change->text, '\n');
        replaceLines(hunks, first, last + 1, feeds - static_cast<std::ptrdiff_t>(last - first));
    }
}

// Between two hunks the lines of both documents run in step, so the line before is the line after moved by how far the hunk above ended apart.
void HunkMapper::replaceLines(std::vector<LineDiff::Hunk>& hunks, std::size_t first, std::size_t end, std::ptrdiff_t added) {
    const auto reached = std::ranges::partition_point(hunks, [first](const LineDiff::Hunk& hunk) { return hunk.afterFirst + hunk.afterCount < first; });
    std::size_t beforeFirst = first;
    std::size_t beforeEnd = end;
    if (reached != hunks.begin()) {
        const LineDiff::Hunk& above = *std::prev(reached);
        const std::size_t aboveBefore = above.beforeFirst + above.beforeCount;
        const std::size_t aboveAfter = above.afterFirst + above.afterCount;
        beforeFirst = first - aboveAfter + aboveBefore;
        beforeEnd = end - aboveAfter + aboveBefore;
    }

    std::size_t afterFirst = first;
    std::size_t afterEnd = end;
    auto past = reached;
    for (; past != hunks.end() && past->afterFirst <= afterEnd; ++past) {
        const std::size_t hunkAfter = past->afterFirst + past->afterCount;
        const std::size_t hunkBefore = past->beforeFirst + past->beforeCount;
        if (past->afterFirst < afterFirst) {
            afterFirst = past->afterFirst;
            beforeFirst = past->beforeFirst;
        }

        beforeEnd = hunkAfter >= afterEnd ? hunkBefore : afterEnd - hunkAfter + hunkBefore;
        afterEnd = std::max(afterEnd, hunkAfter);
    }

    const LineDiff::Hunk joined{.beforeFirst = beforeFirst, .beforeCount = beforeEnd - beforeFirst, .afterFirst = afterFirst, .afterCount = static_cast<std::size_t>(static_cast<std::ptrdiff_t>(afterEnd - afterFirst) + added)};
    const auto rest = hunks.insert(hunks.erase(reached, past), joined);
    for (auto hunk = std::next(rest); hunk != hunks.end(); ++hunk) {
        hunk->afterFirst = static_cast<std::size_t>(static_cast<std::ptrdiff_t>(hunk->afterFirst) + added);
    }
}

} // namespace haylen::text
