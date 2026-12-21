#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace haylen::ui {

// Ranks a text by how well it matches what a person typed to find it, such as a command of the command palette. The characters of the query must appear in the text in order, without regard to case, and a match scores higher the more of its characters start words, follow each other and sit near the start, so `op` ranks `Open project` above `Stop`.
class FuzzyMatch final {
  public:
    // The bounds of the code points that take part: a longer query matches no text, and the characters of a text past its bound are never searched.
    static constexpr std::size_t kMaxQuery = 64;
    static constexpr std::size_t kMaxText = 256;

    // The code points of the text that a query matched, counted from 0, which a list shows in another color, with the storage that finding them takes, which the caller keeps so matching allocates nothing.
    struct Matched {
        std::array<std::uint8_t, kMaxQuery> places{};
        std::size_t count = 0;
        std::array<std::uint8_t, kMaxQuery * kMaxText> from{};
    };

    // Returns the score of a text for a query, higher for a better match, or nothing when the text does not hold the characters of the query in order. An empty query matches every text with a score of 0.
    [[nodiscard]] static std::optional<int> score(std::string_view query, std::string_view text) noexcept;
    [[nodiscard]] static std::optional<int> score(std::string_view query, std::string_view text, Matched& matched) noexcept;

  private:
    static constexpr int kMatch = 16;
    static constexpr int kWordStart = 24;
    static constexpr int kTextStart = 16;
    static constexpr int kConsecutive = 20;
    static constexpr int kGapStart = 3;
    static constexpr int kGap = 1;
    static constexpr int kLeadingLimit = 3;
    static constexpr int kNone = -1000000;

    // The folded code points of a text and whether each one starts a word, up to its bound, with how many it holds or nothing when the text is longer than a query may be.
    template <std::size_t Size> struct Folded {
        std::array<char32_t, Size> codePoints{};
        std::array<bool, Size> wordStarts{};
        std::size_t count = 0;
    };

    [[nodiscard]] static std::optional<int> search(std::string_view query, std::string_view text, Matched* matched) noexcept;
    template <std::size_t Size> static bool fold(std::string_view text, Folded<Size>& folded) noexcept;
    [[nodiscard]] static bool isSeparator(char32_t codePoint) noexcept;
    [[nodiscard]] static bool isUpper(char32_t codePoint) noexcept;
};

} // namespace haylen::ui
