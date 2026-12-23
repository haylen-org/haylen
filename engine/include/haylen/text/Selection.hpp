#pragma once

#include <algorithm>
#include <cstddef>
#include <optional>
#include <vector>

#include "haylen/text/ChangeSet.hpp"
#include "haylen/text/Document.hpp"

namespace haylen::text {

// The carets and selected ranges of an editor: ranges sorted by where they start, with one of them the main range, and ranges that overlap merged into one. Each range runs from its anchor, where it started, to its head, where the caret stands, and keeps the column that vertical moves aim for. Where a wrap splits the text on screen, one position ends a row and starts the next, and `endsRow` puts the head at the end of the row before instead of the start of the row after. Positions are byte offsets.
class Selection final {
  public:
    struct Range {
        std::size_t anchor = 0;
        std::size_t head = 0;
        std::optional<std::size_t> goalColumn{};
        bool endsRow = false;

        [[nodiscard]] std::size_t getFrom() const noexcept {
            return std::min(anchor, head);
        }

        [[nodiscard]] std::size_t getTo() const noexcept {
            return std::max(anchor, head);
        }

        [[nodiscard]] bool empty() const noexcept {
            return anchor == head;
        }

        friend bool operator==(const Range&, const Range&) = default;
    };

    // One caret at the start of the text.
    Selection();

    // The ranges, of which the one at `main` is the main range. The ranges are sorted and overlapping ones merge, and the main range is the one that holds the given main range.
    explicit Selection(std::vector<Range> list, std::size_t main = 0);

    [[nodiscard]] static Selection cursor(std::size_t position);

    // A rectangular selection: one range on each line from the line of the anchor to the line of the head, between the columns of both, where a column counts one for each character and a tab reaches the next stop of `tabSize` columns. A line shorter than the columns takes a caret at its end, and the main range is on the line of the head.
    [[nodiscard]] static Selection rectangle(const Document& document, std::size_t anchorLine, std::size_t anchorColumn, std::size_t headLine, std::size_t headColumn, std::size_t tabSize = 4);

    // The offset of a column of a line, by the columns that `rectangle` counts, or the end of the line when the line is shorter, and the column of an offset.
    [[nodiscard]] static std::size_t findColumn(const Document& document, std::size_t line, std::size_t column, std::size_t tabSize = 4);
    [[nodiscard]] static std::size_t getColumn(const Document& document, std::size_t offset, std::size_t tabSize = 4);

    [[nodiscard]] const std::vector<Range>& getRanges() const noexcept;
    [[nodiscard]] const Range& getMain() const noexcept;
    [[nodiscard]] std::size_t getMainIndex() const noexcept;
    [[nodiscard]] std::size_t size() const noexcept;

    // Maps every range through the changes, where a caret goes after text inserted at it and the goal columns are forgotten.
    [[nodiscard]] Selection map(const ChangeSet& changes) const;

    // Whether every range lies in the document and on the start of a character.
    [[nodiscard]] bool fits(const Document& document) const;

    friend bool operator==(const Selection&, const Selection&) = default;

  private:
    void normalize(std::size_t main);

    std::vector<Range> ranges;
    std::size_t mainIndex = 0;
};

} // namespace haylen::text
