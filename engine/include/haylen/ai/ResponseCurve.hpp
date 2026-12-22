#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"

namespace haylen::ai {

// Turns an input from 0 to 1 into a utility from 0 to 1, with the curve shapes of the infinite axis utility system or a shape that the app or a plugin adds. Inputs and results are clamped to that range.
struct ResponseCurve {
    // With `x` the input, `linear` gives `slope * (x - shift) + offset` and ignores the exponent, `polynomial` gives `slope * (x - shift) ^ exponent + offset`, `logistic` gives `exponent / (1 + e ^ (-slope * (x - shift))) + offset`, `logit` gives `slope * ln((x - shift) / (1 - x + shift)) / 5 + 0.5 + offset`, and `normal` gives `slope * e ^ (-exponent * (x - shift) ^ 2) + offset`. Polynomials treat inputs below the shift as the shift. An `added` shape is the function of `addedShape`, which takes the clamped input and the curve.
    enum class Shape : std::uint8_t {
        Linear,
        Polynomial,
        Logistic,
        Logit,
        Normal,
        Added,
    };

    using AddedShape = std::function<float(float input, const ResponseCurve& curve)>;

    Shape shape = Shape::Linear;
    float slope = 1.0F;
    float exponent = 1.0F;
    float shift = 0.0F;
    float offset = 0.0F;
    AddedShape addedShape{};

    // Throws `std::logic_error` for an `added` shape without its function, and passes on what the function throws.
    [[nodiscard]] float evaluate(float input) const;
};

} // namespace haylen::ai

namespace haylen::core {

template <> struct EnumNames<haylen::ai::ResponseCurve::Shape> : EnumTable<haylen::ai::ResponseCurve::Shape> {
    static constexpr std::array<Entry, 6> kNames{{{"linear", Value::Linear}, {"polynomial", Value::Polynomial}, {"logistic", Value::Logistic}, {"logit", Value::Logit}, {"normal", Value::Normal}, {"added", Value::Added}}};
};

} // namespace haylen::core
