#include "haylen/text/Selection.hpp"

#include <stdexcept>
#include <utility>

#include "haylen/core/Utf8.hpp"

namespace haylen::text {

Selection::Selection() : ranges{Range{}} {}

Selection::Selection(std::vector<Range> list, std::size_t main) : ranges(std::move(list)) {
    if (ranges.empty()) {
        throw std::invalid_argument("A selection needs at least one range.");
    }

    if (main >= ranges.size()) {
        throw std::out_of_range("The main range of a selection must be one of its ranges.");
    }

    normalize(main);
}

Selection Selection::cursor(std::size_t position) {
    return Selection({Range{.anchor = position, .head = position}});
}

Selection Selection::rectangle(const Document& document, std::size_t anchorLine, std::size_t anchorColumn, std::size_t headLine, std::size_t headColumn, std::size_t tabSize) {
    const std::size_t first = std::min(anchorLine, headLine);
    const std::size_t last = std::max(anchorLine, headLine);
    std::vector<Range> lines;
    lines.reserve(last - first + 1);
    for (std::size_t line = first; line <= last; ++line) {
        lines.push_back({.anchor = findColumn(document, line, anchorColumn, tabSize), .head = findColumn(document, line, headColumn, tabSize), .goalColumn = headColumn});
    }

    return Selection(std::move(lines), headLine - first);
}

std::size_t Selection::findColumn(const Document& document, std::size_t line, std::size_t column, std::size_t tabSize) {
    const std::size_t start = document.getLineStart(line);
    const std::string text = document.getLine(line);
    std::size_t reached = 0;
    std::size_t offset = 0;
    while (offset < text.size() && reached < column) {
        const char32_t codePoint = core::Utf8::decode(text, offset);
        reached = codePoint == U'\t' && tabSize > 0 ? (reached / tabSize + 1) * tabSize : reached + 1;
    }

    return start + offset;
}

std::size_t Selection::getColumn(const Document& document, std::size_t offset, std::size_t tabSize) {
    const std::size_t start = document.getLineStart(document.getLineOf(offset));
    const std::string text = document.getText(start, offset);
    std::size_t column = 0;
    std::size_t at = 0;
    while (at < text.size()) {
        const char32_t codePoint = core::Utf8::decode(text, at);
        column = codePoint == U'\t' && tabSize > 0 ? (column / tabSize + 1) * tabSize : column + 1;
    }

    return column;
}

const std::vector<Selection::Range>& Selection::getRanges() const noexcept {
    return ranges;
}

const Selection::Range& Selection::getMain() const noexcept {
    return ranges[mainIndex];
}

std::size_t Selection::getMainIndex() const noexcept {
    return mainIndex;
}

std::size_t Selection::size() const noexcept {
    return ranges.size();
}

Selection Selection::map(const ChangeSet& changes) const {
    std::vector<Range> mapped;
    mapped.reserve(ranges.size());
    for (const Range& range : ranges) {
        if (range.empty()) {
            const std::size_t caret = changes.map(range.head);
            mapped.push_back({.anchor = caret, .head = caret});
            continue;
        }

        const bool forward = range.anchor < range.head;
        const std::size_t from = changes.map(range.getFrom(), ChangeSet::Side::After);
        const std::size_t to = std::max(from, changes.map(range.getTo(), ChangeSet::Side::Before));
        mapped.push_back(forward ? Range{.anchor = from, .head = to} : Range{.anchor = to, .head = from});
    }

    return Selection(std::move(mapped), mainIndex);
}

bool Selection::fits(const Document& document) const {
    return std::ranges::all_of(ranges, [&document](const Range& range) { return range.getTo() <= document.size() && document.isBoundary(range.anchor) && document.isBoundary(range.head); });
}

// Ranges sort by where they start, and a range that starts before the end of the range before it, or two carets at one place, merge into one that keeps the direction of the earlier range.
void Selection::normalize(std::size_t main) {
    const Range kept = ranges[main];
    std::ranges::stable_sort(ranges, [](const Range& lhs, const Range& rhs) { return lhs.getFrom() < rhs.getFrom(); });
    mainIndex = static_cast<std::size_t>(std::ranges::find(ranges, kept) - ranges.begin());

    std::size_t write = 0;
    for (std::size_t read = 1; read < ranges.size(); ++read) {
        Range& previous = ranges[write];
        const Range& current = ranges[read];
        const bool overlaps = current.getFrom() < previous.getTo() || (current.getFrom() == previous.getTo() && (current.empty() || previous.empty()));
        if (!overlaps) {
            ranges[++write] = current;
        } else {
            const std::size_t from = previous.getFrom();
            const std::size_t to = std::max(previous.getTo(), current.getTo());
            const bool forward = previous.anchor <= previous.head;
            previous = forward ? Range{.anchor = from, .head = to} : Range{.anchor = to, .head = from};
        }

        if (read == mainIndex) {
            mainIndex = write;
        }
    }

    ranges.resize(write + 1);
}

} // namespace haylen::text
