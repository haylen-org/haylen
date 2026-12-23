#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/text/ChangeSet.hpp"
#include "haylen/text/Document.hpp"
#include "haylen/text/Selection.hpp"

namespace haylen::ui {

// The edits that typing makes in code at every range of a selection: a new line keeps the indentation of its line and indents once more after an opening bracket, an opening bracket or a quote types its pair around the caret or around the selected text, a closing character that stands after the caret is typed over, a tab indents to the next stop or indents every selected line, and a backspace between an empty pair removes both.
class CodeTyping final {
  public:
    // How code indents, with this many spaces for each level or with a tab at zero, and whether brackets and quotes type their pairs.
    struct Options {
        std::size_t indentWidth = 4;
        bool pairs = true;
    };

    // The changes of an edit, sorted and apart, with the selection after them.
    struct Edit {
        std::vector<text::ChangeSet::Change> changes;
        text::Selection after;
    };

    // Returns the edit that typing a code point makes at every range, or nothing when the code point types as plain text.
    [[nodiscard]] static std::optional<Edit> type(const text::Document& document, const text::Selection& selection, char32_t typed, const Options& options);

    // Returns the edit that follows a code point that another input, such as the native field of the platform, typed alone before one caret, which already stands after it: the indentation of a new line, the closer of an opening bracket or a quote, or the removal of the closer that the code point typed over. Returns nothing when the code point needs nothing more.
    [[nodiscard]] static std::optional<Edit> follow(const text::Document& document, const text::Selection& selection, char32_t typed, const Options& options);

    // Returns the edit of a backspace when every range is a caret between an empty pair, or nothing.
    [[nodiscard]] static std::optional<Edit> erasePair(const text::Document& document, const text::Selection& selection, const Options& options);

    // The closing character of an opening bracket or a quote, or nothing.
    [[nodiscard]] static std::optional<char> findCloser(char opener) noexcept;
    [[nodiscard]] static bool isCloser(char character) noexcept;

  private:
    // What one range turns into: its changes, and where the range goes after the edit, mapped through the edit, a caret at `caret` bytes into the text of its first change, a caret `caret` bytes past its head, which types over a character, or around the text that a pair wraps.
    struct Piece {
        enum class Place : std::uint8_t {
            Map,
            Inside,
            Skip,
            Wrap,
        };

        std::vector<text::ChangeSet::Change> changes{};
        Place place = Place::Map;
        std::size_t caret = 0;
    };

    [[nodiscard]] static Piece typeNewLine(const text::Document& document, const text::Selection::Range& range, const Options& options);
    [[nodiscard]] static Piece typeTab(const text::Document& document, const text::Selection::Range& range, const Options& options);
    [[nodiscard]] static std::optional<Piece> typePair(const text::Document& document, const text::Selection::Range& range, char typed);
    [[nodiscard]] static bool isOpenAt(char before, char after, char typed) noexcept;
    [[nodiscard]] static std::string getIndentUnit(const Options& options);
    [[nodiscard]] static char getCharacterBefore(const text::Document& document, std::size_t offset);
    [[nodiscard]] static char getCharacterAfter(const text::Document& document, std::size_t offset);
    [[nodiscard]] static bool isWordCharacter(char character) noexcept;
    [[nodiscard]] static Edit assemble(const text::Document& document, const text::Selection& selection, std::vector<Piece> pieces);
};

} // namespace haylen::ui
