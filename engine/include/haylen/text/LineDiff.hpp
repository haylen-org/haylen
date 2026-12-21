#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/text/Document.hpp"

namespace haylen::text {

// Compares the lines of two documents: the fewest lines to remove from the document before and to add from the document after that turn one into the other, as hunks in the order of the documents. Lines count from 0. The comparison keeps its storage, so comparing again after an edit allocates only when the documents grow. Documents whose middle, past the lines they share at their start and their end, differs in more than `kMaxChanges` lines compare that middle as one hunk, so the work stays bounded.
class LineDiff final {
  public:
    // The lines from `beforeFirst` that the document after replaces with its lines from `afterFirst`, where either count may be 0.
    struct Hunk {
        std::size_t beforeFirst = 0;
        std::size_t beforeCount = 0;
        std::size_t afterFirst = 0;
        std::size_t afterCount = 0;

        friend bool operator==(const Hunk&, const Hunk&) = default;
    };

    static constexpr std::size_t kMaxChanges = 1000;

    // Keeps the lines of the document before, which every later comparison reads.
    void setBefore(const Document& before);

    // Compares the document before with the document after, and returns hunks that stay valid until the next comparison.
    [[nodiscard]] std::span<const Hunk> compare(const Document& after);

  private:
    struct Lines {
        std::string text;
        std::vector<std::size_t> starts;

        void read(const Document& document);
        [[nodiscard]] std::size_t size() const noexcept;
        [[nodiscard]] std::string_view get(std::size_t line) const noexcept;
    };

    [[nodiscard]] bool isSame(std::size_t before, std::size_t after) const noexcept;
    [[nodiscard]] std::optional<std::size_t> search(std::size_t shared, std::size_t beforeCount, std::size_t afterCount);
    void trace(std::size_t shared, std::size_t beforeCount, std::size_t afterCount, std::size_t steps);
    void addChange(std::size_t before, std::size_t after, bool removed);

    Lines before;
    Lines after;
    std::vector<std::ptrdiff_t> frontier;
    std::vector<std::ptrdiff_t> history;
    std::vector<Hunk> hunks;
};

} // namespace haylen::text
