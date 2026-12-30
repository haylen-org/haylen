#include "haylen/text/Segmenter.hpp"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>

#include <SheenBidi/SheenBidi.h>
#include <graphemebreak.h>
#include <linebreak.h>

extern "C" {
#include <eastasianwidthdef.h>
#include <emojidef.h>
}

#include "haylen/text/LanguageSegmenters.hpp"

namespace haylen::text {

struct Segmenter::Workspace {
    std::unique_ptr<_SBScriptLocator, decltype(&SBScriptLocatorRelease)> locator{SBScriptLocatorCreate(), &SBScriptLocatorRelease};
    std::vector<char> breaks;
    std::string language;
};

Segmenter::Segmenter(std::shared_ptr<const LanguageSegmenters> segmenters) : languages(segmenters ? std::move(segmenters) : std::make_shared<const LanguageSegmenters>()), workspace(std::make_unique<Workspace>()) {}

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

    languages->segmentScripts(text, scripts);
}

// A character starts where the text does whatever a segmenter says, so a caret always has a place before it.
void Segmenter::findGraphemeStarts(std::u32string_view text, std::vector<bool>& starts) {
    findUnicodeCharacters(text, workspace->breaks, starts);
    if (text.empty()) {
        return;
    }

    languages->segmentCharacters(text, starts);
    starts.front() = true;
}

// The libunibreak segmenter writes a break after empty text, so empty text returns before it runs.
void Segmenter::findUnicodeCharacters(std::u32string_view text, std::vector<char>& storage, std::vector<bool>& starts) {
    starts.assign(text.size(), false);
    if (text.empty()) {
        return;
    }

    storage.resize(text.size());
    set_graphemebreaks_utf32(reinterpret_cast<const utf32_t*>(text.data()), text.size(), nullptr, storage.data());
    for (std::size_t index = 0; index < text.size(); ++index) {
        starts[index] = index == 0 || storage[index - 1] == GRAPHEMEBREAK_BREAK;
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
    languages->segmentLines(text, language, found);
}

// A slash joins the parts of a path or an address, and a hyphen-minus between two letters or digits the parts of one name, such as an identifier, a file name or a date, so a line breaks there only when the whole name does not fit on it. A soft hyphen shows a hyphen where a line breaks after it.
void Segmenter::keepNames(std::u32string_view text, std::vector<Break>& found) {
    for (std::size_t index = 0; index + 1 < text.size(); ++index) {
        const bool slash = text[index] == U'/';
        const bool hyphen = index > 0 && text[index] == U'-' && isLetterOrDigit(text[index - 1]) && isLetterOrDigit(text[index + 1]);
        if ((slash || hyphen) && found[index] == Break::Allowed) {
            found[index] = Break::Overflow;
        } else if (text[index] == kSoftHyphen && found[index] == Break::Allowed) {
            found[index] = Break::Hyphenated;
        }
    }
}

// A string opens at a quote that follows no letter or digit, so the apostrophe of a word in a comment opens none, and closes at the same quote that no backslash escapes, or where its line ends.
void Segmenter::keepCode(std::u32string_view text, std::size_t begin, std::size_t end, std::vector<Break>& found) {
    bool indenting = begin == 0 || found[begin - 1] == Break::Mandatory;
    for (std::size_t index = begin; index < end; ++index) {
        indenting = indenting && isSpace(text[index]);
        if ((indenting && found[index] == Break::Allowed) || found[index] == Break::Hyphenated) {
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

bool Segmenter::isSpace(char32_t codePoint) noexcept {
    return codePoint == U'\t' || SBCodepointGetGeneralCategory(codePoint) == SBGeneralCategoryZS;
}

bool Segmenter::isSymbolOrSeparator(char32_t codePoint) noexcept {
    const SBGeneralCategory category = SBCodepointGetGeneralCategory(codePoint);
    return (category >= SBGeneralCategorySM && category <= SBGeneralCategorySO) || (category >= SBGeneralCategoryZS && category <= SBGeneralCategoryZP);
}

bool Segmenter::isPunctuation(char32_t codePoint) noexcept {
    const SBGeneralCategory category = SBCodepointGetGeneralCategory(codePoint);
    return category >= SBGeneralCategoryPD && category <= SBGeneralCategorySK;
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
