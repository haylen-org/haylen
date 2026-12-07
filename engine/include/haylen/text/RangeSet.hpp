#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/text/ChangeSet.hpp"

namespace haylen::text {

// Ranges of a document with a value each, sorted by where they start, that follow the edits of the document: the tokens of a highlighter, diagnostics, the matches of a search, folds, hints and the styles of rich text. Each owner gives the values its own meaning, such as the kind of a token. Positions are byte offsets. The ranges live in chunks that count from a base, so an edit moves the chunks after it by their base and maps only the ranges that it touches.
class RangeSet final {
  public:
    struct Range {
        std::size_t from = 0;
        std::size_t to = 0;
        std::uint32_t value = 0;

        friend bool operator==(const Range&, const Range&) = default;
    };

    void add(const Range& range);

    // Removes the ranges that start from `begin` up to `end`, or at `begin` when both are equal, and adds the given ranges, which must start there too, so an owner that works line by line replaces the ranges of a line.
    void replace(std::size_t begin, std::size_t end, std::span<const Range> added);

    void clear() noexcept;
    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] bool empty() const noexcept;

    // Appends the ranges that start from `begin` up to `end` to the list, in order.
    void findStarting(std::size_t begin, std::size_t end, std::vector<Range>& found) const;

    // Appends the ranges that overlap the range from `begin` to `end`, or that are empty and stand inside it, to the list, in order.
    void findOverlapping(std::size_t begin, std::size_t end, std::vector<Range>& found) const;

    // Maps every range through the changes: its start stays after text inserted at it and its end before, and a range whose text the changes deleted goes away.
    void map(const ChangeSet& changes);

  private:
    // A range of a chunk, which starts `from` bytes after the base of its chunk.
    struct Local {
        std::size_t from = 0;
        std::size_t length = 0;
        std::uint32_t value = 0;
    };

    // Ranges sorted by their start, where the first one starts at the base, with the end of the range that reaches furthest.
    struct Chunk {
        std::size_t base = 0;
        std::size_t reach = 0;
        std::vector<Local> ranges;

        [[nodiscard]] std::size_t getLast() const noexcept;
    };

    static constexpr std::size_t kChunkSize = 256;

    [[nodiscard]] std::size_t findChunk(std::size_t position) const noexcept;
    void insertSorted(const Range& range);
    void eraseStarting(std::size_t begin, std::size_t end);
    void mapChunk(Chunk& chunk, const ChangeSet& changes);
    void splitChunk(std::size_t index);
    void dropEmptyChunks();
    static void normalize(Chunk& chunk) noexcept;

    std::vector<Chunk> chunks;
    std::size_t count = 0;
    std::size_t longest = 0;
    std::vector<std::ptrdiff_t> shifts;
};

} // namespace haylen::text
