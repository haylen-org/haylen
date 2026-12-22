#include "runtime/cldr/NumberPattern.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>

#include "haylen/core/Utf8.hpp"
#include "haylen/text/Segmenter.hpp"

namespace haylen::platform::cldr {

// The integer of the number part counts its zeros, its groups lie between its commas from the right, and the fraction counts its zeros and its hashes.
NumberPattern::NumberPattern(std::string_view pattern) {
    const std::size_t separator = pattern.find(';');
    std::string_view number;
    positive = split(pattern.substr(0, separator), number);
    if (separator != std::string_view::npos) {
        std::string_view ignored;
        negative = split(pattern.substr(separator + 1), ignored);
    }

    const std::size_t point = number.find('.');
    const std::string_view integer = number.substr(0, point);
    const std::string_view fraction = point == std::string_view::npos ? std::string_view() : number.substr(point + 1);
    minimumInteger = static_cast<int>(std::ranges::count(integer, '0'));
    minimumFraction = static_cast<int>(std::ranges::count(fraction, '0'));
    maximumFraction = minimumFraction + static_cast<int>(std::ranges::count(fraction, '#'));

    const std::size_t last = integer.rfind(',');
    if (last == std::string_view::npos) {
        return;
    }

    primaryGroup = static_cast<int>(integer.size() - last - 1);
    const std::size_t previous = integer.rfind(',', last - 1);
    secondaryGroup = previous == std::string_view::npos || last == 0 ? primaryGroup : static_cast<int>(last - previous - 1);
}

// A compact pattern without text around its zeros writes the whole number, and one with text writes the number divided by its scale with at least one digit.
NumberPattern NumberPattern::compact(std::string_view pattern) {
    NumberPattern result(pattern);
    const bool abbreviates = !result.positive.prefix.empty() || !result.positive.suffix.empty();
    result.scaleDigits = abbreviates ? result.minimumInteger : 0;
    result.minimumInteger = 1;
    return result;
}

// The number part runs from the first digit sign outside quotes to the last one, and the texts around it are the affixes.
NumberPattern::Affixes NumberPattern::split(std::string_view pattern, std::string_view& number) {
    constexpr std::string_view kDigitSigns = "#0,.";
    std::size_t begin = std::string_view::npos;
    std::size_t end = 0;
    bool quoted = false;
    for (std::size_t index = 0; index < pattern.size(); ++index) {
        const char sign = pattern[index];
        if (sign == '\'') {
            quoted = !quoted;
            continue;
        }

        if (quoted || kDigitSigns.find(sign) == std::string_view::npos) {
            continue;
        }

        begin = std::min(begin, index);
        end = index + 1;
    }

    if (begin == std::string_view::npos) {
        number = {};
        return {.prefix = std::string(pattern), .suffix = {}};
    }

    number = pattern.substr(begin, end - begin);
    return {.prefix = std::string(pattern.substr(0, begin)), .suffix = std::string(pattern.substr(end))};
}

// Quotes keep their text, two quotes give one, and the signs of percent, minus and currency take the marks of the locale and the symbol.
std::string NumberPattern::expand(std::string_view affix, const Locale& locale, std::string_view symbol) {
    std::string text;
    bool quoted = false;
    for (std::size_t index = 0; index < affix.size(); ++index) {
        const char sign = affix[index];
        if (sign == '\'') {
            if (index + 1 < affix.size() && affix[index + 1] == '\'') {
                text.push_back('\'');
                ++index;
            } else {
                quoted = !quoted;
            }

            continue;
        }

        if (quoted) {
            text.push_back(sign);
        } else if (affix.substr(index).starts_with(kCurrencySign)) {
            text.append(symbol);
            index += kCurrencySign.size() - 1;
        } else if (sign == '%') {
            text.append(locale.percentSign);
        } else if (sign == '-') {
            text.append(locale.minusSign);
        } else {
            text.push_back(sign);
        }
    }

    return text;
}

// A currency whose symbol touches the digits with a character that is no symbol and no space, such as the letters of `CHF`, takes a space between them.
bool NumberPattern::needsSpace(std::string_view symbol, bool last) {
    if (symbol.empty()) {
        return false;
    }

    std::size_t offset = 0;
    char32_t edge = core::Utf8::decode(symbol, offset);
    while (last && offset < symbol.size()) {
        edge = core::Utf8::decode(symbol, offset);
    }

    return !text::Segmenter::isSymbolOrSeparator(edge);
}

// The digits group only when the integer reaches the minimum grouping digits of the locale past its first group, so `1234` stays whole in Spanish.
std::string NumberPattern::writeDigits(const Locale& locale, double value, int fractionMinimum, int fractionMaximum, bool grouping) const {
    std::string plain = std::format("{:.{}f}", std::fabs(value), fractionMaximum);
    std::string fraction;
    if (const std::size_t point = plain.find('.'); point != std::string::npos) {
        fraction = plain.substr(point + 1);
        plain.resize(point);
        while (static_cast<int>(fraction.size()) > fractionMinimum && fraction.back() == '0') {
            fraction.pop_back();
        }
    }

    if (plain == "0" && minimumInteger == 0 && !fraction.empty()) {
        plain.clear();
    }

    while (static_cast<int>(plain.size()) < minimumInteger) {
        plain.insert(plain.begin(), '0');
    }

    const bool groups = grouping && primaryGroup > 0 && static_cast<int>(plain.size()) >= primaryGroup + locale.minimumGroupingDigits;
    std::string text;
    int size = primaryGroup;
    int count = 0;
    for (auto digit = plain.rbegin(); digit != plain.rend(); ++digit) {
        if (groups && count == size) {
            text.insert(0, locale.groupMark);
            count = 0;
            size = secondaryGroup;
        }

        text.insert(0, locale.digits[static_cast<std::size_t>(*digit - '0')]);
        ++count;
    }

    if (fraction.empty()) {
        return text;
    }

    text.append(locale.decimalMark);
    for (const char digit : fraction) {
        text.append(locale.digits[static_cast<std::size_t>(digit - '0')]);
    }

    return text;
}

std::string NumberPattern::write(const Locale& locale, double value, int fractionMinimum, int fractionMaximum, bool grouping, std::string_view symbol) const {
    const std::string digits = writeDigits(locale, value, fractionMinimum, fractionMaximum, grouping);
    const bool zero = std::format("{:.{}f}", std::fabs(value), fractionMaximum).find_first_of("123456789") == std::string::npos;
    const bool minus = std::signbit(value) && !zero;
    const Affixes& affixes = minus && negative ? *negative : positive;

    std::string text = minus && !negative ? locale.minusSign : std::string();
    text += expand(affixes.prefix, locale, symbol);
    if (affixes.prefix.ends_with(kCurrencySign) && needsSpace(symbol, true)) {
        text.append(kCurrencySpace);
    }

    text += digits;
    if (affixes.suffix.starts_with(kCurrencySign) && needsSpace(symbol, false)) {
        text.append(kCurrencySpace);
    }

    text += expand(affixes.suffix, locale, symbol);
    return text;
}

} // namespace haylen::platform::cldr
