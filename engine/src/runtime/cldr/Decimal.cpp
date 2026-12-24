#include "runtime/cldr/Decimal.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <string_view>

namespace haylen::platform::cldr {

// The scientific form of a number holds its shortest digits and its power of ten, such as `1.005e+00`.
Decimal::Decimal(double value) : negative(std::signbit(value)) {
    std::array<char, 32> text{};
    const std::to_chars_result written = std::to_chars(text.data(), text.data() + text.size(), std::fabs(value), std::chars_format::scientific);
    const std::string_view number(text.data(), written.ptr);
    const std::size_t mark = number.find('e');
    std::ranges::copy_if(number.substr(0, mark), std::back_inserter(digits), [](char sign) { return sign != '.'; });
    digits.erase(digits.find_last_not_of('0') + 1);

    const char* power = number.data() + mark + 1;
    if (*power == '+') {
        ++power;
    }

    std::from_chars(power, written.ptr, point);
    ++point;
}

void Decimal::shift(int places) noexcept {
    point += places;
}

void Decimal::round(int fractionDigits) {
    const int kept = point + fractionDigits;
    if (kept >= static_cast<int>(digits.size())) {
        return;
    }

    if (kept < 0) {
        digits.clear();
        return;
    }

    const bool up = digits[static_cast<std::size_t>(kept)] >= '5';
    digits.resize(static_cast<std::size_t>(kept));
    if (!up) {
        digits.erase(digits.find_last_not_of('0') + 1);
        return;
    }

    // The nines at the end turn into zeros, which leave, and carry into the digit before them.
    digits.erase(digits.find_last_not_of('9') + 1);
    if (digits.empty()) {
        digits = "1";
        ++point;
    } else {
        ++digits.back();
    }
}

int Decimal::countIntegerDigits() const noexcept {
    return digits.empty() ? 0 : std::max(point, 0);
}

std::string Decimal::getInteger() const {
    const auto count = static_cast<std::size_t>(countIntegerDigits());
    if (count == 0) {
        return "0";
    }

    std::string integer = digits.substr(0, count);
    integer.resize(count, '0');
    return integer;
}

std::string Decimal::getFraction() const {
    if (digits.empty() || point >= static_cast<int>(digits.size())) {
        return {};
    }

    return point < 0 ? std::string(static_cast<std::size_t>(-point), '0') + digits : digits.substr(static_cast<std::size_t>(point));
}

double Decimal::getMagnitude() const noexcept {
    double magnitude = 0.0;
    for (const char digit : digits) {
        magnitude = magnitude * 10.0 + (digit - '0');
    }

    const int power = point - static_cast<int>(digits.size());
    return power < 0 ? magnitude / std::pow(10.0, -power) : magnitude * std::pow(10.0, power);
}

} // namespace haylen::platform::cldr
