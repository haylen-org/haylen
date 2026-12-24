#include "haylen/core/JsonNumber.hpp"

#include <fast_float/fast_float.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <format>
#include <limits>
#include <stdexcept>
#include <utility>

namespace haylen::core {

double JsonNumber::fromFloat(float value) noexcept {
    std::array<char, 32> text{};
    const std::to_chars_result written = std::to_chars(text.data(), text.data() + text.size(), value);
    double shortest = 0.0;
    fast_float::from_chars(text.data(), written.ptr, shortest);
    return shortest;
}

bool JsonNumber::fitsFloat(double number) noexcept {
    return std::fabs(number) < kRoundingLimit;
}

float JsonNumber::toFloat(const Json& value) {
    const auto number = value.get<double>();
    if (!fitsFloat(number)) {
        throw std::invalid_argument(std::format("The number {:.14g} lies outside the numbers from {:.14g} to {:.14g} that the engine holds.", number, static_cast<double>(std::numeric_limits<float>::lowest()), static_cast<double>(std::numeric_limits<float>::max())));
    }

    const auto largest = static_cast<double>(std::numeric_limits<float>::max());
    return static_cast<float>(std::clamp(number, -largest, largest));
}

std::optional<std::int64_t> JsonNumber::toWhole(const Json& value) {
    if (value.is_number_unsigned() && !std::in_range<std::int64_t>(value.get<std::uint64_t>())) {
        return std::nullopt;
    }

    if (value.is_number_integer()) {
        return value.get<std::int64_t>();
    }

    if (!value.is_number_float() || std::trunc(value.get<double>()) != value.get<double>() || std::abs(value.get<double>()) >= 0x1p63) {
        return std::nullopt;
    }

    return static_cast<std::int64_t>(value.get<double>());
}

float JsonNumber::toFloat(const Json& object, std::string_view key, float fallback) {
    const auto found = object.find(key);
    return found != object.end() ? toFloat(*found) : fallback;
}

} // namespace haylen::core
