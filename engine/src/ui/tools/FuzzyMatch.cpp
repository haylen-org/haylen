#include "ui/tools/FuzzyMatch.hpp"

#include <algorithm>
#include <cstddef>

#include "haylen/core/Utf8.hpp"
#include "text/CaseFolding.hpp"

namespace haylen::ui {

std::optional<int> FuzzyMatch::score(std::string_view query, std::string_view text) noexcept {
    return search(query, text, nullptr);
}

std::optional<int> FuzzyMatch::score(std::string_view query, std::string_view text, Matched& matched) noexcept {
    matched.count = 0;
    return search(query, text, &matched);
}

// Each code point of the query lands on the best place of the text for it given the places of the ones before it, row by row, so the score is the best of every way the query fits the text. A match gains for starting a word and for following the match before it, and pays for each character it skips. The place each match came from leads back from the best last one through the places of the whole query.
std::optional<int> FuzzyMatch::search(std::string_view query, std::string_view text, Matched* matched) noexcept {
    Folded<kMaxQuery> needle;
    if (!fold(query, needle)) {
        return std::nullopt;
    }

    if (needle.count == 0) {
        return 0;
    }

    Folded<kMaxText> haystack;
    fold(text, haystack);
    std::array<int, kMaxText> previous{};
    std::array<int, kMaxText> current{};
    for (std::size_t row = 0; row < needle.count; ++row) {
        int bestBefore = kNone;
        std::size_t bestColumn = 0;
        for (std::size_t column = 0; column < haystack.count; ++column) {
            const int place = static_cast<int>(column);
            if (row > 0 && column >= 2 && previous[column - 2] != kNone && previous[column - 2] + (kGap * (place - 2)) > bestBefore) {
                bestBefore = previous[column - 2] + (kGap * (place - 2));
                bestColumn = column - 2;
            }

            if (haystack.codePoints[column] != needle.codePoints[row]) {
                current[column] = kNone;
                continue;
            }

            const int bonus = kMatch + (haystack.wordStarts[column] ? kWordStart : 0) + (column == 0 ? kTextStart : 0);
            if (row == 0) {
                current[column] = bonus - std::min(place, kLeadingLimit);
                continue;
            }

            const int following = column >= 1 && previous[column - 1] != kNone ? previous[column - 1] + kConsecutive : kNone;
            const int skipping = bestBefore != kNone ? bestBefore - (kGap * (place - 1)) - kGapStart : kNone;
            const int best = std::max(following, skipping);
            current[column] = best == kNone ? kNone : best + bonus;
            if (matched != nullptr && best != kNone) {
                matched->from[row * kMaxText + column] = static_cast<std::uint8_t>(following >= skipping ? column - 1 : bestColumn);
            }
        }

        std::swap(previous, current);
    }

    const auto found = std::max_element(previous.begin(), previous.begin() + static_cast<std::ptrdiff_t>(haystack.count));
    if (found == previous.begin() + static_cast<std::ptrdiff_t>(haystack.count) || *found == kNone) {
        return std::nullopt;
    }

    if (matched != nullptr) {
        auto column = static_cast<std::size_t>(found - previous.begin());
        matched->count = needle.count;
        for (std::size_t row = needle.count; row-- > 0;) {
            matched->places[row] = static_cast<std::uint8_t>(column);
            column = matched->from[row * kMaxText + column];
        }
    }

    return *found;
}

// A word starts at the start of the text, after a space or a mark of punctuation, at a capital that follows a letter that is not one, and at a digit that follows a letter.
template <std::size_t Size> bool FuzzyMatch::fold(std::string_view text, Folded<Size>& folded) noexcept {
    std::size_t offset = 0;
    char32_t before = U' ';
    while (offset < text.size()) {
        if (folded.count == Size) {
            return false;
        }

        const char32_t codePoint = core::Utf8::decode(text, offset);
        const bool digit = codePoint >= U'0' && codePoint <= U'9';
        const bool digitBefore = before >= U'0' && before <= U'9';
        const bool capital = isUpper(codePoint) && !isUpper(before);
        folded.wordStarts[folded.count] = !isSeparator(codePoint) && (isSeparator(before) || capital || (digit && !digitBefore));
        folded.codePoints[folded.count] = text::CaseFolding::fold(codePoint);
        ++folded.count;
        before = codePoint;
    }

    return true;
}

bool FuzzyMatch::isSeparator(char32_t codePoint) noexcept {
    const bool letter = (codePoint >= U'a' && codePoint <= U'z') || (codePoint >= U'A' && codePoint <= U'Z');
    const bool digit = codePoint >= U'0' && codePoint <= U'9';
    return codePoint < 0x80U && !letter && !digit;
}

bool FuzzyMatch::isUpper(char32_t codePoint) noexcept {
    return text::CaseFolding::fold(codePoint) != codePoint;
}

} // namespace haylen::ui
