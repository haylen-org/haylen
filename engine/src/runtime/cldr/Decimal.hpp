#pragma once

#include <string>

namespace haylen::platform::cldr {

// A number by the digits that people read: those of the shortest decimal that reads back as the same number, so 1.005 rounds to 1.01 as it is written and not by the nearest binary number, which lies below it. The formatters of the systems count the same digits.
class Decimal final {
  public:
    explicit Decimal(double value);

    // Moves the decimal mark to the right by the places, or to the left by negative ones, which multiplies by a power of ten without rounding.
    void shift(int places) noexcept;

    // Keeps this many digits after the decimal mark and rounds a tie away from zero.
    void round(int fractionDigits);

    // Whether the number is below zero, which a number that rounded to zero is not.
    [[nodiscard]] bool isNegative() const noexcept {
        return negative && !digits.empty();
    }

    // The digits before the decimal mark, which are 0 for a number below one.
    [[nodiscard]] int countIntegerDigits() const noexcept;

    [[nodiscard]] std::string getInteger() const;
    [[nodiscard]] std::string getFraction() const;

    // The number without its sign.
    [[nodiscard]] double getMagnitude() const noexcept;

  private:
    // The digits from the first one that is not zero to the last one, none for zero, and how many of them stand before the decimal mark.
    std::string digits;
    int point = 0;
    bool negative = false;
};

} // namespace haylen::platform::cldr
