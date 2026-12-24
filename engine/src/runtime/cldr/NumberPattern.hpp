#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "runtime/cldr/Decimal.hpp"
#include "runtime/cldr/Locale.hpp"

namespace haylen::platform::cldr {

// A pattern of the CLDR that writes a number, such as `#,##0.###`, `#,##0 %`, `¤#,##0.00;(¤#,##0.00)` or the `00K` of a compact number: the texts before and after the digits of positive and negative numbers, the sizes of the groups of the digits and the digits that its fraction and its integer show.
class NumberPattern final {
  public:
    explicit NumberPattern(std::string_view pattern);

    // A pattern of a compact number, whose zeros count the digits that the number shows before its scale, such as the two of `00K` for 12K, and that writes at least one digit.
    [[nodiscard]] static NumberPattern compact(std::string_view pattern);

    [[nodiscard]] int getMinimumFractionDigits() const noexcept {
        return minimumFraction;
    }

    [[nodiscard]] int getMaximumFractionDigits() const noexcept {
        return maximumFraction;
    }

    // The digits that a compact pattern shows before its scale, and 0 for a compact pattern that writes the whole number, such as the `0` that German gives thousands.
    [[nodiscard]] int getScaleDigits() const noexcept {
        return scaleDigits;
    }

    // Writes the number with the marks and the digits of the locale, its fraction between the given digits, its groups where grouping is on and the symbol of a currency in place of `¤`.
    [[nodiscard]] std::string write(const Locale& locale, Decimal value, int fractionMinimum, int fractionMaximum, bool grouping, std::string_view symbol) const;

  private:
    // The text before and after the digits as the pattern writes it, with its quotes and its special characters.
    struct Affixes {
        std::string prefix;
        std::string suffix;
    };

    static constexpr std::string_view kCurrencySign = "\u00A4";
    static constexpr std::string_view kCurrencySpace = "\u00A0";

    [[nodiscard]] static Affixes split(std::string_view pattern, std::string_view& number);
    [[nodiscard]] static std::string expand(std::string_view affix, const Locale& locale, std::string_view symbol);
    [[nodiscard]] static bool needsSpace(std::string_view symbol, bool last);
    [[nodiscard]] std::string writeDigits(const Locale& locale, const Decimal& value, int fractionMinimum, bool grouping) const;

    Affixes positive;
    std::optional<Affixes> negative;
    int minimumInteger = 1;
    int scaleDigits = 0;
    int primaryGroup = 0;
    int secondaryGroup = 0;
    int minimumFraction = 0;
    int maximumFraction = 0;
};

} // namespace haylen::platform::cldr
