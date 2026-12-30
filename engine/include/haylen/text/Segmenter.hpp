#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/core/EnumTable.hpp"

namespace haylen::text {

class LanguageSegmenters;

// Splits text into the pieces layout works with, by the rules of Unicode and then of the language segmenters: the scripts of its runs, its grapheme clusters and the places where a line may break. A segmenter keeps the storage of the libraries it runs and writes into lists its caller keeps, so segmenting text again allocates nothing once that storage has grown to the length of the text.
class Segmenter final {
  public:
    // What a line may do after a code point. A line takes an overflow break only when the word around it is wider than a whole line, such as after a slash of a path, so a name stays whole while it fits. A hyphenated break splits a word that does not fit in the rest of its line, which then ends with a hyphen that the text does not hold.
    enum class Break : std::uint8_t {
        Never,
        Overflow,
        Allowed,
        Mandatory,
        Hyphenated,
    };

    // A segmenter that follows the language segmenters given, such as those of the font library, or without them those of the engine alone.
    explicit Segmenter(std::shared_ptr<const LanguageSegmenters> segmenters = nullptr);
    ~Segmenter();
    Segmenter(const Segmenter&) = delete;
    Segmenter& operator=(const Segmenter&) = delete;

    // Writes the ISO 15924 tag of the script of every code point, where punctuation, digits and marks take the script of the run around them.
    void findScripts(std::u32string_view text, std::vector<std::uint32_t>& scripts);

    // Writes whether a grapheme cluster, a letter with its marks or an emoji sequence, starts at every code point.
    void findGraphemeStarts(std::u32string_view text, std::vector<bool>& starts);

    // Writes the grapheme starts that the Unicode rules alone find, working in the storage that the caller keeps.
    static void findUnicodeCharacters(std::u32string_view text, std::vector<char>& storage, std::vector<bool>& starts);

    // Writes whether a line may break after every code point by the Unicode line breaking rules, tailored to the language when it has rules of its own, such as Japanese and Chinese, and then by the language segmenters, such as between the phrases of Thai. A slash, and a hyphen-minus inside a name, give only overflow breaks, so paths, addresses, identifiers and dates break at their joints only when they are wider than a line, and a soft hyphen gives a hyphenated break.
    void findLineBreaks(std::u32string_view text, std::string_view language, std::vector<Break>& found);

    // Tailors the breaks of a run of code from `begin` to `end`, which breaks only between its tokens: a string, from a quote to the same quote, gives only overflow breaks, the indentation of a line never ends it, and no word of it takes a hyphen.
    static void keepCode(std::u32string_view text, std::size_t begin, std::size_t end, std::vector<Break>& found);

    [[nodiscard]] static bool isSpace(char32_t codePoint) noexcept;

    // Tells whether a code point is a symbol or a separator of Unicode, such as a currency sign or a space, which the spacing of currencies keeps beside digits without a space of its own.
    [[nodiscard]] static bool isSymbolOrSeparator(char32_t codePoint) noexcept;

    // Tells whether a code point is a punctuation mark or a sign that stands between words in any script, such as a quote, a dash, the ideographic full stop or a currency sign. The underscore and the other connectors join the letters around them, and pictographs such as emojis are no signs.
    [[nodiscard]] static bool isPunctuation(char32_t codePoint) noexcept;

    // Tells whether a code point ends a paragraph by the Unicode Bidirectional Algorithm: a line feed, a carriage return, next line, the paragraph separator or an information separator from U+001C to U+001E.
    [[nodiscard]] static bool isParagraphSeparator(char32_t codePoint) noexcept;

    // Tells whether a code point draws nothing of its own, such as joiners, variation selectors, direction marks and control characters like the tab, so a font needs no glyph for it.
    [[nodiscard]] static bool isInvisible(char32_t codePoint) noexcept;

    // Tells whether a code point belongs to no script of its own, such as spaces, punctuation and digits, so it may draw with the font of the text around it.
    [[nodiscard]] static bool isCommon(char32_t codePoint) noexcept;

    // Tells whether a code point shows as an emoji unless a variation selector asks for its text form: a wide pictograph such as an emoji face or a star, a skin tone modifier or a regional indicator of a flag. Narrow pictographs such as the sun and the heart show as text unless U+FE0F asks for the emoji.
    [[nodiscard]] static bool hasEmojiPresentation(char32_t codePoint) noexcept;

    // Returns the mirrored form of a code point a right-to-left run draws, such as `)` for `(`, or the code point itself.
    [[nodiscard]] static char32_t getMirror(char32_t codePoint) noexcept;

  private:
    // The script locator of SheenBidi, the breaks that libunibreak writes and the language tag it reads.
    struct Workspace;

    static constexpr char32_t kSoftHyphen = U'\U000000AD';
    static constexpr char32_t kFirstSkinTone = U'\U0001F3FB';
    static constexpr char32_t kLastSkinTone = U'\U0001F3FF';
    static constexpr char32_t kFirstRegionalIndicator = U'\U0001F1E6';
    static constexpr char32_t kLastRegionalIndicator = U'\U0001F1FF';

    static void keepNames(std::u32string_view text, std::vector<Break>& found);
    [[nodiscard]] static bool isLetterOrDigit(char32_t codePoint) noexcept;
    [[nodiscard]] static bool isQuote(char32_t codePoint) noexcept;

    std::shared_ptr<const LanguageSegmenters> languages;
    std::unique_ptr<Workspace> workspace;
};

} // namespace haylen::text

namespace haylen::core {

template <> struct EnumNames<haylen::text::Segmenter::Break> : EnumTable<haylen::text::Segmenter::Break> {
    static constexpr std::array<Entry, 5> kNames{{{"never", Value::Never}, {"overflow", Value::Overflow}, {"allowed", Value::Allowed}, {"mandatory", Value::Mandatory}, {"hyphenated", Value::Hyphenated}}};
};

} // namespace haylen::core
