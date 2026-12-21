#include "haylen/text/LineDiff.hpp"

#include <algorithm>

namespace haylen::text {

void LineDiff::Lines::read(const Document& document) {
    text.clear();
    document.appendText(0, document.size(), text);
    starts.clear();
    starts.push_back(0);
    for (std::size_t at = text.find('\n'); at != std::string::npos; at = text.find('\n', at + 1)) {
        starts.push_back(at + 1);
    }
}

std::size_t LineDiff::Lines::size() const noexcept {
    return starts.size();
}

std::string_view LineDiff::Lines::get(std::size_t line) const noexcept {
    const std::size_t end = line + 1 < starts.size() ? starts[line + 1] - 1 : text.size();
    return std::string_view(text).substr(starts[line], end - starts[line]);
}

void LineDiff::setBefore(const Document& document) {
    before.read(document);
}

// The lines that both documents share at their start and at their end stay out of the search, so an edit of a long document searches only the lines around it.
std::span<const LineDiff::Hunk> LineDiff::compare(const Document& document) {
    after.read(document);
    hunks.clear();
    const std::size_t beforeLines = before.size();
    const std::size_t afterLines = after.size();
    std::size_t shared = 0;
    while (shared < beforeLines && shared < afterLines && isSame(shared, shared)) {
        ++shared;
    }

    std::size_t ending = 0;
    while (ending < beforeLines - shared && ending < afterLines - shared && isSame(beforeLines - 1 - ending, afterLines - 1 - ending)) {
        ++ending;
    }

    const std::size_t beforeCount = beforeLines - shared - ending;
    const std::size_t afterCount = afterLines - shared - ending;
    if (beforeCount == 0 && afterCount == 0) {
        return hunks;
    }

    const std::optional<std::size_t> steps = beforeCount == 0 || afterCount == 0 ? std::nullopt : search(shared, beforeCount, afterCount);
    if (!steps) {
        hunks.push_back({.beforeFirst = shared, .beforeCount = beforeCount, .afterFirst = shared, .afterCount = afterCount});
        return hunks;
    }

    trace(shared, beforeCount, afterCount, *steps);
    return hunks;
}

bool LineDiff::isSame(std::size_t beforeLine, std::size_t afterLine) const noexcept {
    return before.get(beforeLine) == after.get(afterLine);
}

// The search walks the diagonals of the grid of the two documents one change at a time and keeps, for every diagonal, the furthest point that it reached, whose rows the trace reads back. Each step keeps the points of its diagonals from `-step` to `step`, so the points of step `d` start at `d * d`.
std::optional<std::size_t> LineDiff::search(std::size_t shared, std::size_t beforeCount, std::size_t afterCount) {
    const auto limit = static_cast<std::ptrdiff_t>(std::min(beforeCount + afterCount, kMaxChanges));
    const auto width = static_cast<std::ptrdiff_t>(beforeCount);
    const auto height = static_cast<std::ptrdiff_t>(afterCount);
    frontier.assign(static_cast<std::size_t>(2 * limit + 3), 0);
    history.clear();
    const std::ptrdiff_t middle = limit + 1;
    for (std::ptrdiff_t step = 0; step <= limit; ++step) {
        bool reached = false;
        for (std::ptrdiff_t diagonal = -step; diagonal <= step; diagonal += 2) {
            const std::ptrdiff_t below = frontier[static_cast<std::size_t>(middle + diagonal - 1)];
            const std::ptrdiff_t above = frontier[static_cast<std::size_t>(middle + diagonal + 1)];
            const bool down = diagonal == -step || (diagonal != step && below < above);
            std::ptrdiff_t x = down ? above : below + 1;
            std::ptrdiff_t y = x - diagonal;
            while (x < width && y < height && isSame(shared + static_cast<std::size_t>(x), shared + static_cast<std::size_t>(y))) {
                ++x;
                ++y;
            }

            frontier[static_cast<std::size_t>(middle + diagonal)] = x;
            reached = reached || (x >= width && y >= height);
        }

        const auto first = frontier.begin() + (middle - step);
        history.insert(history.end(), first, first + (2 * step + 1));
        if (reached) {
            return static_cast<std::size_t>(step);
        }
    }

    return std::nullopt;
}

// The trace walks back from the end of both documents through the points that each step kept, and every step back is one line removed or added.
void LineDiff::trace(std::size_t shared, std::size_t beforeCount, std::size_t afterCount, std::size_t steps) {
    auto x = static_cast<std::ptrdiff_t>(beforeCount);
    auto y = static_cast<std::ptrdiff_t>(afterCount);
    for (auto step = static_cast<std::ptrdiff_t>(steps); step > 0; --step) {
        const std::ptrdiff_t* previous = history.data() + (step - 1) * (step - 1) + (step - 1);
        const std::ptrdiff_t diagonal = x - y;
        const bool down = diagonal == -step || (diagonal != step && previous[diagonal - 1] < previous[diagonal + 1]);
        const std::ptrdiff_t from = down ? diagonal + 1 : diagonal - 1;
        x = previous[from];
        y = x - from;
        addChange(shared + static_cast<std::size_t>(x), shared + static_cast<std::size_t>(y), !down);
    }

    std::ranges::reverse(hunks);
}

// The changes arrive from the end of the documents, so a change joins the hunk after it when it touches its start.
void LineDiff::addChange(std::size_t beforeLine, std::size_t afterLine, bool removed) {
    if (!hunks.empty()) {
        Hunk& next = hunks.back();
        if (removed && beforeLine + 1 == next.beforeFirst && afterLine == next.afterFirst) {
            next.beforeFirst = beforeLine;
            ++next.beforeCount;
            return;
        }

        if (!removed && afterLine + 1 == next.afterFirst && beforeLine == next.beforeFirst) {
            next.afterFirst = afterLine;
            ++next.afterCount;
            return;
        }
    }

    hunks.push_back({.beforeFirst = beforeLine, .beforeCount = removed ? 1U : 0U, .afterFirst = afterLine, .afterCount = removed ? 0U : 1U});
}

} // namespace haylen::text
