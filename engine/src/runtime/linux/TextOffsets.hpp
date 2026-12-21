#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/platform/AccessibilityElement.hpp"

namespace haylen::platform::linux {

// The text of an accessible element as AT-SPI counts it, in code points, with the units that screen readers move through and what an update changes in it. The engine selects and edits whole characters, letters with their marks, so a place inside a character stands for that character.
class TextOffsets final {
  public:
    // The units that a reader moves through. The engine knows where words and lines start, so a word or a line runs to the start of the next one, a sentence is the whole text and a paragraph ends after each break of a line in the value.
    enum class Unit : std::uint8_t {
        Character,
        Word,
        Sentence,
        Line,
        Paragraph,
    };

    // A range of code points of the text.
    struct Range {
        std::int32_t start = 0;
        std::int32_t end = 0;

        [[nodiscard]] bool operator==(const Range&) const = default;
    };

    // Code points that left or joined the text, at the place where they start.
    struct Edit {
        std::int32_t start = 0;
        std::int32_t length = 0;
        std::string text;
    };

    // What an update changed in the text of an element: the code points that left, then the ones that joined, the caret where it moved, and whether the selection changed while text was selected.
    struct Change {
        std::optional<Edit> removed;
        std::optional<Edit> inserted;
        std::optional<std::int32_t> caret;
        bool selectionChanged = false;
    };

    // An element without characters has an empty text.
    explicit TextOffsets(const AccessibilityElement& element);

    // Whether the element serves its text to readers: one with characters, or a field that takes a selection or a new text, whose text may be empty.
    [[nodiscard]] static bool hasText(const AccessibilityElement& element) noexcept;

    // The unit of a boundary or a granularity of AT-SPI, by its number in `atspi-constants.h`, or nothing for a number that AT-SPI does not define. The engine knows where words, sentences and lines start and not where they end, so the boundaries at the starts and at the ends of a unit both move by the unit.
    [[nodiscard]] static std::optional<Unit> fromBoundary(std::uint32_t boundary) noexcept;
    [[nodiscard]] static std::optional<Unit> fromGranularity(std::uint32_t granularity) noexcept;

    // What changed between the text that the readers know and the text of an update, where the code points that left and joined lie between the characters that both share at the start and at the end.
    [[nodiscard]] static Change compare(const AccessibilityElement& before, const AccessibilityElement& after);

    [[nodiscard]] std::int32_t getLength() const noexcept;
    [[nodiscard]] std::uint32_t getCharacterCount() const noexcept;

    // The caret is the end of the selection.
    [[nodiscard]] std::int32_t getCaret() const noexcept;
    [[nodiscard]] Range getSelection() const noexcept;

    // The text of a range, whose start clamps to the text and whose end, when negative or past the text, is the end of the text.
    [[nodiscard]] std::string getText(Range range) const;

    // The unit that holds a place, or the unit before or after it for a negative or a positive shift, which is empty at the start or at the end of the text where no unit lies. A place at or past the end of the text lies in the last unit, except for a character, which has none there.
    [[nodiscard]] Range getRange(Unit unit, std::int32_t place, int shift) const;

    // The code point at a place, or 0 outside the text.
    [[nodiscard]] char32_t getCodePoint(std::int32_t place) const noexcept;

    // The character that holds a place, and the first character that starts at or after it, where a negative place or one past the text is the end of the text.
    [[nodiscard]] std::uint32_t toCharacter(std::int32_t place) const noexcept;
    [[nodiscard]] std::uint32_t toCharacterAfter(std::int32_t place) const noexcept;

  private:
    // The units of the boundaries and the granularities of AT-SPI, in the order that `atspi-constants.h` numbers them.
    static constexpr std::array<Unit, 7> kBoundaryUnits{Unit::Character, Unit::Word, Unit::Word, Unit::Sentence, Unit::Sentence, Unit::Line, Unit::Line};
    static constexpr std::array<Unit, 5> kGranularityUnits{Unit::Character, Unit::Word, Unit::Sentence, Unit::Line, Unit::Paragraph};

    [[nodiscard]] std::int32_t toPlace(std::uint32_t character) const noexcept;
    [[nodiscard]] std::uint32_t clampPlace(std::int32_t place) const noexcept;
    [[nodiscard]] std::string_view getCharacter(std::uint32_t character) const noexcept;
    [[nodiscard]] bool isBreak(std::uint32_t character) const noexcept;
    [[nodiscard]] std::vector<std::uint32_t> getBoundaries(Unit unit) const;
    [[nodiscard]] Edit getEdit(std::uint32_t first, std::uint32_t last) const;

    std::string value;
    // The code point and the byte where each character starts, where the bytes end with the size of the value.
    std::vector<std::uint32_t> places;
    std::vector<std::uint32_t> bytes;
    std::vector<std::uint32_t> wordStarts;
    std::vector<std::uint32_t> lineStarts;
    std::uint32_t length = 0;
    std::uint32_t selectionStart = 0;
    std::uint32_t selectionEnd = 0;
};

} // namespace haylen::platform::linux
