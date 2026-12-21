#pragma once

#include <cstddef>
#include <limits>
#include <optional>
#include <regex>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/text/Document.hpp"

namespace haylen::text {

// Finds a text in a document, in one pass over its chunks whatever the length of the text. Matches never overlap, and without `matchCase` letters compare by the simple case folding of Unicode, so `Ä` finds `ä` and `Σ` finds `σ`. With `wholeWord`, a match stands between characters that are no letters, digits or underscores, where every character outside ASCII counts as a letter except spaces and punctuation. With `regex`, the text is a regular expression of the syntax of JavaScript that matches inside one line, whose matches of no characters count for nothing, and without `matchCase` it compares the letters of ASCII without their case. Where a wide character holds two bytes, a character past the basic plane of Unicode reads as two characters of the expression.
class Search final {
  public:
    struct Options {
        bool matchCase = false;
        bool wholeWord = false;
        bool regex = false;
    };

    struct Match {
        std::size_t from = 0;
        std::size_t to = 0;

        friend bool operator==(const Match&, const Match&) = default;
    };

    // Appends the matches that lie inside the range from `begin` to `end`, at most `limit` of them, to the list, and tells whether it stopped at the limit.
    static bool findAll(const Document& document, std::string_view query, const Options& options, std::vector<Match>& found, std::size_t begin = 0, std::size_t end = std::numeric_limits<std::size_t>::max(), std::size_t limit = std::numeric_limits<std::size_t>::max());

    // The first match that starts at the position or after it, and with `wrap` the first match of the text when none follows.
    [[nodiscard]] static std::optional<Match> findNext(const Document& document, std::string_view query, std::size_t position, const Options& options, bool wrap = true);

    // The last match that ends at the position or before it, and with `wrap` the last match of the text when none comes before.
    [[nodiscard]] static std::optional<Match> findPrevious(const Document& document, std::string_view query, std::size_t position, const Options& options, bool wrap = true);

    // The text that replaces a match: the replacement as it is, or for a regular expression the replacement with `$&` for the match, `$1` to `$99` for its groups and `$$` for a dollar sign.
    [[nodiscard]] static std::string expand(const Document& document, std::string_view query, const Options& options, const Match& match, std::string_view replacement);

  private:
    // The code points of a line as the regular expressions of the standard library read them, with the offset in the document of each unit and of the end of the line.
    struct WideLine {
        std::wstring text;
        std::vector<std::size_t> offsets;
    };

    static bool findPattern(const Document& document, std::string_view query, const Options& options, std::vector<Match>& found, std::size_t begin, std::size_t end, std::size_t limit);
    static void findInLine(const Document& document, const std::wregex& pattern, const WideLine& line, const Options& options, std::vector<Match>& found, std::size_t begin, std::size_t end, std::size_t limit);
    [[nodiscard]] static std::wregex compile(std::string_view query, const Options& options);
    static void readLine(const Document& document, std::size_t line, WideLine& wide);
    static void appendWide(std::wstring& wide, char32_t codePoint);
    [[nodiscard]] static std::string toText(std::wstring_view wide);
    [[nodiscard]] static std::optional<char32_t> findBefore(const Document& document, std::size_t offset);
    [[nodiscard]] static bool isWordCharacter(std::optional<char32_t> codePoint) noexcept;

    // A code point of the text with the offset where it starts.
    struct Symbol {
        char32_t codePoint = 0;
        std::size_t offset = 0;
    };

    // The matcher of Knuth, Morris and Pratt over the folded code points of the query, which keeps the starts of the last code points it read to place a match.
    class Matcher final {
      public:
        Matcher(std::string_view query, const Options& options);

        // Reads the code points of a piece of the text that follows the pieces before it, from the start offset, appending the matches it completes until the list holds `limit` of them.
        void readPiece(std::string_view piece, std::vector<Match>& found, std::size_t limit);

        // Ends the text before the character after it, if any, which confirms or refuses a match that waits for it.
        void finish(std::optional<char32_t> after, std::vector<Match>& found, std::size_t limit);

        // Starts reading at the offset, after the character before it, if any.
        void start(std::size_t offset, std::optional<char32_t> before) noexcept;

      private:
        void read(char32_t codePoint, std::size_t next, std::vector<Match>& found, std::size_t limit);
        [[nodiscard]] char32_t normalize(char32_t codePoint) const noexcept;

        Options settings;
        std::u32string pattern;
        std::vector<std::size_t> failure;
        std::vector<Symbol> recent;
        std::size_t state = 0;
        std::size_t count = 0;
        std::size_t offset = 0;
        std::optional<char32_t> previous;
        std::optional<Match> pending;
    };

    static void requireRange(const Document& document, std::string_view query, std::size_t begin, std::size_t end);
};

} // namespace haylen::text
