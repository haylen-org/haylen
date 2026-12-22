#include "haylen/text/Segmenter.hpp"

#include <algorithm>
#include <memory>
#include <string>

#include <SheenBidi/SheenBidi.h>
#include <graphemebreak.h>
#include <linebreak.h>

extern "C" {
#include <eastasianwidthdef.h>
#include <emojidef.h>
}

#include "text/PhraseBreaker.hpp"

namespace haylen::text {

struct Segmenter::Workspace {
    std::unique_ptr<_SBScriptLocator, decltype(&SBScriptLocatorRelease)> locator{SBScriptLocatorCreate(), &SBScriptLocatorRelease};
    std::vector<char> breaks;
    std::string language;
    std::vector<bool> thaiGraphemes;
};

Segmenter::Segmenter() : workspace(std::make_unique<Workspace>()) {}

Segmenter::~Segmenter() = default;

void Segmenter::findScripts(std::u32string_view text, std::vector<std::uint32_t>& scripts) {
    scripts.assign(text.size(), SBScriptGetUnicodeTag(SBScriptZYYY));
    if (text.empty()) {
        return;
    }

    const SBCodepointSequence sequence{SBStringEncodingUTF32, text.data(), text.size()};
    SBScriptLocatorRef locator = workspace->locator.get();
    SBScriptLocatorLoadCodepoints(locator, &sequence);

    while (SBScriptLocatorMoveNext(locator) != 0) {
        const SBScriptAgent& agent = *SBScriptLocatorGetAgent(locator);
        std::fill_n(scripts.begin() + static_cast<std::ptrdiff_t>(agent.offset), agent.length, SBScriptGetUnicodeTag(agent.script));
    }
}

// The libunibreak segmenter writes a break after empty text, so empty text returns before it runs.
void Segmenter::findGraphemeStarts(std::u32string_view text, std::vector<bool>& starts) {
    starts.assign(text.size(), false);
    if (text.empty()) {
        return;
    }

    std::vector<char>& breaks = workspace->breaks;
    breaks.resize(text.size());
    set_graphemebreaks_utf32(reinterpret_cast<const utf32_t*>(text.data()), text.size(), nullptr, breaks.data());
    for (std::size_t index = 0; index < text.size(); ++index) {
        starts[index] = index == 0 || breaks[index - 1] == GRAPHEMEBREAK_BREAK;
    }
}

void Segmenter::findLineBreaks(std::u32string_view text, std::string_view language, std::vector<Break>& found) {
    found.assign(text.size(), Break::Never);
    if (text.empty()) {
        return;
    }

    std::vector<char>& breaks = workspace->breaks;
    std::string& tag = workspace->language;
    breaks.resize(text.size());
    tag.assign(language);
    set_linebreaks_utf32(reinterpret_cast<const utf32_t*>(text.data()), text.size(), tag.empty() ? nullptr : tag.c_str(), breaks.data());
    for (std::size_t index = 0; index < text.size(); ++index) {
        if (breaks[index] == LINEBREAK_MUSTBREAK) {
            found[index] = Break::Mandatory;
        } else if (breaks[index] == LINEBREAK_ALLOWBREAK) {
            found[index] = Break::Allowed;
        }
    }

    keepNames(text, found);
    addThaiPhrases(text, found);
}

// A slash joins the parts of a path or an address, and a hyphen-minus between two letters or digits the parts of one name, such as an identifier, a file name or a date, so a line breaks there only when the whole name does not fit on it.
void Segmenter::keepNames(std::u32string_view text, std::vector<Break>& found) {
    for (std::size_t index = 0; index + 1 < text.size(); ++index) {
        const bool slash = text[index] == U'/';
        const bool hyphen = index > 0 && text[index] == U'-' && isLetterOrDigit(text[index - 1]) && isLetterOrDigit(text[index + 1]);
        if ((slash || hyphen) && found[index] == Break::Allowed) {
            found[index] = Break::Overflow;
        }
    }
}

// A string opens at a quote that follows no letter or digit, so the apostrophe of a word in a comment opens none, and closes at the same quote that no backslash escapes, or where its line ends.
void Segmenter::keepCode(std::u32string_view text, std::size_t begin, std::size_t end, std::vector<Break>& found) {
    bool indenting = begin == 0 || found[begin - 1] == Break::Mandatory;
    for (std::size_t index = begin; index < end; ++index) {
        indenting = indenting && isSpace(text[index]);
        if (indenting && found[index] == Break::Allowed) {
            found[index] = Break::Never;
        }

        indenting = indenting || found[index] == Break::Mandatory;
    }

    for (std::size_t index = begin; index < end; ++index) {
        if (!isQuote(text[index]) || (index > 0 && isLetterOrDigit(text[index - 1]))) {
            continue;
        }

        std::size_t close = index + 1;
        while (close < end && text[close] != text[index] && found[close - 1] != Break::Mandatory) {
            close += text[close] == U'\\' && close + 1 < end ? 2U : 1U;
        }

        close = std::min(close, end - 1);
        for (std::size_t inside = index; inside < close; ++inside) {
            if (found[inside] == Break::Allowed) {
                found[inside] = Break::Overflow;
            }
        }

        index = close;
    }
}

bool Segmenter::isQuote(char32_t codePoint) noexcept {
    return codePoint == U'\'' || codePoint == U'"' || codePoint == U'`';
}

bool Segmenter::isLetterOrDigit(char32_t codePoint) noexcept {
    const SBGeneralCategory category = SBCodepointGetGeneralCategory(codePoint);
    return (category >= SBGeneralCategoryLU && category <= SBGeneralCategoryLO) || (category >= SBGeneralCategoryND && category <= SBGeneralCategoryNO);
}

// Thai writes no spaces between words, which the Unicode rules leave unbroken, so its runs may also break between the phrases the Thai model finds, where a grapheme cluster starts.
void Segmenter::addThaiPhrases(std::u32string_view text, std::vector<Break>& found) {
    std::vector<bool>& graphemes = workspace->thaiGraphemes;
    graphemes.clear();
    std::size_t begin = 0;
    while (begin < text.size()) {
        if (!PhraseBreaker::isThai(text[begin])) {
            ++begin;
            continue;
        }

        std::size_t end = begin + 1;
        while (end < text.size() && PhraseBreaker::isThai(text[end])) {
            ++end;
        }

        if (graphemes.empty()) {
            findGraphemeStarts(text, graphemes);
        }

        const std::vector<bool> phrases = PhraseBreaker::findThaiPhrases(text.substr(begin, end - begin));
        for (std::size_t offset = 1; offset < phrases.size(); ++offset) {
            const std::size_t index = begin + offset;
            if (phrases[offset] && graphemes[index] && found[index - 1] == Break::Never) {
                found[index - 1] = Break::Allowed;
            }
        }

        begin = end;
    }
}

bool Segmenter::isSpace(char32_t codePoint) noexcept {
    return codePoint == U'\t' || SBCodepointGetGeneralCategory(codePoint) == SBGeneralCategoryZS;
}

bool Segmenter::isSymbolOrSeparator(char32_t codePoint) noexcept {
    const SBGeneralCategory category = SBCodepointGetGeneralCategory(codePoint);
    return (category >= SBGeneralCategorySM && category <= SBGeneralCategorySO) || (category >= SBGeneralCategoryZS && category <= SBGeneralCategoryZP);
}

bool Segmenter::isParagraphSeparator(char32_t codePoint) noexcept {
    return SBCodepointGetBidiType(codePoint) == SBBidiTypeB;
}

bool Segmenter::isInvisible(char32_t codePoint) noexcept {
    const bool selector = (codePoint >= U'\U0000FE00' && codePoint <= U'\U0000FE0F') || (codePoint >= U'\U000E0100' && codePoint <= U'\U000E01EF') || (codePoint >= U'\U0000180B' && codePoint <= U'\U0000180F');
    const SBGeneralCategory category = SBCodepointGetGeneralCategory(codePoint);
    return selector || codePoint == U'\U0000034F' || category == SBGeneralCategoryCF || category == SBGeneralCategoryCC;
}

bool Segmenter::isCommon(char32_t codePoint) noexcept {
    const SBScript script = SBCodepointGetScript(codePoint);
    return script == SBScriptZYYY || script == SBScriptZINH;
}

// The pictographs that Unicode presents as emoji by default are the wide ones, which East Asian text sets in a full cell.
bool Segmenter::hasEmojiPresentation(char32_t codePoint) noexcept {
    const bool skinTone = codePoint >= kFirstSkinTone && codePoint <= kLastSkinTone;
    const bool regionalIndicator = codePoint >= kFirstRegionalIndicator && codePoint <= kLastRegionalIndicator;
    const bool widePictograph = ub_is_extended_pictographic(codePoint) && ub_get_char_eaw_class(codePoint) == EAW_W;
    return skinTone || regionalIndicator || widePictograph;
}

char32_t Segmenter::getMirror(char32_t codePoint) noexcept {
    const SBCodepoint mirror = SBCodepointGetMirror(codePoint);
    return mirror != 0 ? mirror : codePoint;
}

} // namespace haylen::text
