#include "haylen/text/RangeSet.hpp"

#include <algorithm>
#include <format>
#include <iterator>
#include <stdexcept>
#include <utility>

namespace haylen::text {

void RangeSet::add(const Range& range) {
    if (range.from > range.to) {
        throw std::invalid_argument(std::format("A range must not end at {} before it starts at {}.", range.to, range.from));
    }

    insertSorted(range);
}

void RangeSet::replace(std::size_t begin, std::size_t end, std::span<const Range> added) {
    if (end < begin) {
        throw std::invalid_argument(std::format("The area of a replacement must not end at {} before it starts at {}.", end, begin));
    }

    const std::size_t limit = std::max(end, begin + 1);
    for (const Range& range : added) {
        if (range.from > range.to || range.from < begin || range.from >= limit) {
            throw std::invalid_argument(std::format("The range from {} to {} must start from {} up to {}.", range.from, range.to, begin, end));
        }
    }

    eraseStarting(begin, limit);
    for (const Range& range : added) {
        insertSorted(range);
    }
}

void RangeSet::clear() noexcept {
    chunks.clear();
    count = 0;
    longest = 0;
}

std::size_t RangeSet::size() const noexcept {
    return count;
}

bool RangeSet::empty() const noexcept {
    return count == 0;
}

void RangeSet::findStarting(std::size_t begin, std::size_t end, std::vector<Range>& found) const {
    for (std::size_t index = findChunk(begin); index < chunks.size(); ++index) {
        const Chunk& chunk = chunks[index];
        if (chunk.base >= end) {
            return;
        }

        for (const Local& local : chunk.ranges) {
            const std::size_t from = chunk.base + local.from;
            if (from >= end) {
                return;
            }

            if (from >= begin) {
                found.push_back({.from = from, .to = from + local.length, .value = local.value});
            }
        }
    }
}

// No range is longer than the longest one, so the ranges that reach into the area start at most that far before it.
void RangeSet::findOverlapping(std::size_t begin, std::size_t end, std::vector<Range>& found) const {
    const std::size_t earliest = begin > longest ? begin - longest : 0;
    for (std::size_t index = findChunk(earliest); index < chunks.size(); ++index) {
        const Chunk& chunk = chunks[index];
        if (chunk.base > end) {
            return;
        }

        if (chunk.base + chunk.reach < begin) {
            continue;
        }

        for (const Local& local : chunk.ranges) {
            const std::size_t from = chunk.base + local.from;
            const std::size_t to = from + local.length;
            if (from > end) {
                return;
            }

            const bool overlaps = from < end && to > begin;
            const bool inside = local.length == 0 && from >= begin;
            if (overlaps || inside) {
                found.push_back({.from = from, .to = to, .value = local.value});
            }
        }
    }
}

// A chunk that lies between two changes, apart from both, moves by the shift of the changes before it without touching its ranges.
void RangeSet::map(const ChangeSet& changes) {
    const std::vector<ChangeSet::Change>& list = changes.getChanges();
    if (list.empty()) {
        return;
    }

    shifts.clear();
    shifts.push_back(0);
    for (const ChangeSet::Change& change : list) {
        const auto removed = static_cast<std::ptrdiff_t>(change.to - change.from);
        const auto inserted = static_cast<std::ptrdiff_t>(change.text.size());
        shifts.push_back(shifts.back() + inserted - removed);
    }

    for (Chunk& chunk : chunks) {
        const std::size_t first = chunk.base;
        const std::size_t last = chunk.base + chunk.reach;
        const auto next = std::ranges::partition_point(list, [first](const ChangeSet::Change& change) { return change.to < first; });
        const auto index = static_cast<std::size_t>(std::distance(list.begin(), next));
        if (next == list.end() || last < next->from) {
            chunk.base = static_cast<std::size_t>(static_cast<std::ptrdiff_t>(chunk.base) + shifts[index]);
            continue;
        }

        mapChunk(chunk, changes);
    }

    dropEmptyChunks();
}

std::size_t RangeSet::Chunk::getLast() const noexcept {
    return base + ranges.back().from;
}

// The first chunk whose last range starts at the position or after it.
std::size_t RangeSet::findChunk(std::size_t position) const noexcept {
    const auto found = std::ranges::partition_point(chunks, [position](const Chunk& chunk) { return chunk.getLast() < position; });
    return static_cast<std::size_t>(std::distance(chunks.begin(), found));
}

// The range goes into the last chunk that starts at it or before it, after the ranges that start where it does.
void RangeSet::insertSorted(const Range& range) {
    longest = std::max(longest, range.to - range.from);
    ++count;
    if (chunks.empty()) {
        chunks.push_back({.base = range.from, .reach = range.to - range.from, .ranges = {{.from = 0, .length = range.to - range.from, .value = range.value}}});
        return;
    }

    const auto after = std::ranges::partition_point(chunks, [&range](const Chunk& chunk) { return chunk.base <= range.from; });
    const std::size_t index = after == chunks.begin() ? 0 : static_cast<std::size_t>(std::distance(chunks.begin(), after)) - 1;
    Chunk& chunk = chunks[index];
    if (range.from < chunk.base) {
        const std::size_t moved = chunk.base - range.from;
        for (Local& local : chunk.ranges) {
            local.from += moved;
        }

        chunk.base = range.from;
    }

    const Local inserted{.from = range.from - chunk.base, .length = range.to - range.from, .value = range.value};
    const auto at = std::ranges::upper_bound(chunk.ranges, inserted.from, {}, &Local::from);
    chunk.ranges.insert(at, inserted);
    normalize(chunk);
    if (chunk.ranges.size() > kChunkSize) {
        splitChunk(index);
    }
}

void RangeSet::eraseStarting(std::size_t begin, std::size_t end) {
    for (std::size_t index = findChunk(begin); index < chunks.size() && chunks[index].base < end; ++index) {
        Chunk& chunk = chunks[index];
        const std::size_t before = chunk.ranges.size();
        std::erase_if(chunk.ranges, [&chunk, begin, end](const Local& local) { return chunk.base + local.from >= begin && chunk.base + local.from < end; });
        count -= before - chunk.ranges.size();
        normalize(chunk);
    }

    dropEmptyChunks();
}

// Mapping keeps the order of the starts, and a range that the changes emptied is dropped in the same pass.
void RangeSet::mapChunk(Chunk& chunk, const ChangeSet& changes) {
    std::size_t write = 0;
    for (const Local& local : chunk.ranges) {
        const std::size_t from = changes.map(chunk.base + local.from, ChangeSet::Side::After);
        const std::size_t to = std::max(from, changes.map(chunk.base + local.from + local.length, ChangeSet::Side::Before));
        if (to == from && local.length > 0) {
            continue;
        }

        longest = std::max(longest, to - from);
        chunk.ranges[write++] = {.from = from, .length = to - from, .value = local.value};
    }

    count -= chunk.ranges.size() - write;
    chunk.ranges.resize(write);
    chunk.base = 0;
    std::ranges::stable_sort(chunk.ranges, {}, &Local::from);
    normalize(chunk);
}

void RangeSet::splitChunk(std::size_t index) {
    Chunk& full = chunks[index];
    const auto middle = full.ranges.begin() + static_cast<std::ptrdiff_t>(full.ranges.size() / 2);
    Chunk second{.base = full.base, .reach = 0, .ranges = {middle, full.ranges.end()}};
    full.ranges.erase(middle, full.ranges.end());
    normalize(full);
    normalize(second);
    chunks.insert(chunks.begin() + static_cast<std::ptrdiff_t>(index) + 1, std::move(second));
}

void RangeSet::dropEmptyChunks() {
    std::erase_if(chunks, [](const Chunk& chunk) { return chunk.ranges.empty(); });
}

// Moves the base to the first range and measures the reach of the chunk.
void RangeSet::normalize(Chunk& chunk) noexcept {
    if (chunk.ranges.empty()) {
        return;
    }

    const std::size_t moved = chunk.ranges.front().from;
    chunk.base += moved;
    chunk.reach = 0;
    for (Local& local : chunk.ranges) {
        local.from -= moved;
        chunk.reach = std::max(chunk.reach, local.from + local.length);
    }
}

} // namespace haylen::text
