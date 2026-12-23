#include "3d/nodes/BehaviorMath3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <format>
#include <limits>
#include <numbers>
#include <string>
#include <utility>

#include "3d/nodes/BehaviorFunction3D.hpp"

namespace haylen::nodes3d {

class BehaviorMath3D::NumericOperation final : public BehaviorOperation3D {
  public:
    explicit NumericOperation(const Numeric& value) noexcept : numeric(value) {}

    void evaluate(BehaviorCall3D& call) const override {
        const BehaviorValue3D::Type type = call.getInput(0).type;
        BehaviorValue3D result = BehaviorValue3D::getZero(type);
        for (std::size_t place = 0; place < BehaviorValue3D::getCount(type); ++place) {
            if (type == BehaviorValue3D::Type::Int || type == BehaviorValue3D::Type::Bool) {
                std::array<std::int32_t, 3> whole{};
                for (std::size_t input = 0; input < numeric.inputs; ++input) {
                    whole[input] = call.getInput(input).getInt();
                }

                // The bits of a boolean are its lowest one, so the bitwise operations are its logic.
                const std::int32_t value = numeric.whole(whole);
                result.numbers[place] = type == BehaviorValue3D::Type::Bool ? value & 1 : value;
                continue;
            }

            std::array<double, 3> real{};
            for (std::size_t input = 0; input < numeric.inputs; ++input) {
                real[input] = call.getInput(input).numbers[place];
            }

            result.numbers[place] = numeric.real(real);
        }

        call.setOutput(0, result);
    }

  private:
    const Numeric& numeric;
};

class BehaviorMath3D::ComparisonOperation final : public BehaviorOperation3D {
  public:
    explicit ComparisonOperation(const Comparison& value) noexcept : comparison(value) {}

    void evaluate(BehaviorCall3D& call) const override {
        const BehaviorValue3D left = call.getInput(0);
        const BehaviorValue3D& right = call.getInput(1);
        const bool holds = left.type == BehaviorValue3D::Type::Int ? comparison.whole(left.getInt(), right.getInt()) : comparison.real(left.getFloat(), right.getFloat());
        call.setOutput(0, BehaviorValue3D::fromBool(holds));
    }

  private:
    const Comparison& comparison;
};

// The first input is the selection, the second the default, and the ones after them belong to the cases in their order.
class BehaviorMath3D::SwitchOperation final : public BehaviorOperation3D {
  public:
    explicit SwitchOperation(std::vector<std::int32_t> values) noexcept : cases(std::move(values)) {}

    void evaluate(BehaviorCall3D& call) const override {
        const auto position = std::ranges::find(cases, call.getInput(0).getInt());
        const std::size_t input = position != cases.end() ? static_cast<std::size_t>(position - cases.begin()) + 2 : 1;
        call.setOutput(0, call.getInput(input));
    }

  private:
    std::vector<std::int32_t> cases;
};

void BehaviorMath3D::addTo(BehaviorOperations3D& operations) {
    using Constant = std::pair<std::string_view, double>;
    for (const auto& [name, value] : {Constant("math/E", std::numbers::e), Constant("math/Pi", std::numbers::pi), Constant("math/Tau", 2.0 * std::numbers::pi), Constant("math/Inf", std::numeric_limits<double>::infinity()), Constant("math/NaN", std::numeric_limits<double>::quiet_NaN())}) {
        // clang-format off
        operations.addBuiltIn({}, name, [value](BehaviorSetup3D& setup) {
            setup.addOutput("value", BehaviorGraphData3D::Constant{.value = BehaviorValue3D::fromFloat(value)});
            return std::make_unique<BehaviorOperation3D>();
        });
        // clang-format on
    }

    for (const Numeric& numeric : getNumerics()) {
        operations.addBuiltIn({}, numeric.name, [&numeric](BehaviorSetup3D& setup) { return makeNumeric(setup, numeric); });
    }

    for (const Comparison& comparison : getComparisons()) {
        operations.addBuiltIn({}, comparison.name, [&comparison](BehaviorSetup3D& setup) { return makeComparison(setup, comparison); });
    }

    using Type = BehaviorValue3D::Type;
    for (const Conversion& conversion : {Conversion{"type/boolToInt", Type::Bool, Type::Int}, Conversion{"type/boolToFloat", Type::Bool, Type::Float}, Conversion{"type/intToBool", Type::Int, Type::Bool}, Conversion{"type/intToFloat", Type::Int, Type::Float}, Conversion{"type/floatToBool", Type::Float, Type::Bool}, Conversion{"type/floatToInt", Type::Float, Type::Int}}) {
        // clang-format off
        operations.addBuiltIn({}, conversion.name, [conversion](BehaviorSetup3D& setup) {
            setup.addInput("a", conversion.from);
            setup.addOutput("value", conversion.to);
            return std::make_unique<BehaviorFunction3D>(convert);
        });
        // clang-format on
    }

    operations.addBuiltIn({}, "math/eq", makeEquality);
    operations.addBuiltIn({}, "ref/eq", makeReferenceEquality);
    operations.addBuiltIn({}, "math/select", makeSelect);
    operations.addBuiltIn({}, "math/switch", makeSwitch);
    operations.addBuiltIn({}, "math/random", makeRandom);
}

// The negative zero counts as less than the positive one, and a `NaN` stays.
double BehaviorMath3D::min(double left, double right) noexcept {
    if (std::isnan(left) || std::isnan(right)) {
        return std::numeric_limits<double>::quiet_NaN();
    }

    if (left == right) {
        return std::signbit(left) ? left : right;
    }

    return left < right ? left : right;
}

double BehaviorMath3D::max(double left, double right) noexcept {
    return -min(-left, -right);
}

std::unique_ptr<BehaviorOperation3D> BehaviorMath3D::makeNumeric(BehaviorSetup3D& setup, const Numeric& numeric) {
    static constexpr std::array<std::string_view, 3> kInputs{"a", "b", "c"};
    const BehaviorValue3D::Type type = setup.getInput("a");
    const bool isLogic = type == BehaviorValue3D::Type::Bool && numeric.real == nullptr && numeric.whole != nullptr && numeric.domain == Domain::Vector;
    const bool fits = type == BehaviorValue3D::Type::Int ? numeric.whole != nullptr : numeric.real != nullptr && takes(numeric.domain, type);
    if (!fits && !isLogic) {
        setup.fail(std::format("does not work on values of the type \"{}\"", core::EnumNames<BehaviorValue3D::Type>::name(type)));
    }

    for (std::size_t input = 0; input < numeric.inputs; ++input) {
        setup.addInput(kInputs[input], type);
    }

    setup.addOutput("value", type);
    return std::make_unique<NumericOperation>(numeric);
}

std::unique_ptr<BehaviorOperation3D> BehaviorMath3D::makeComparison(BehaviorSetup3D& setup, const Comparison& comparison) {
    const BehaviorValue3D::Type type = setup.getInput("a");
    const bool fits = type == BehaviorValue3D::Type::Float || (type == BehaviorValue3D::Type::Int && comparison.whole != nullptr);
    if (!fits) {
        setup.fail(std::format("does not compare values of the type \"{}\"", core::EnumNames<BehaviorValue3D::Type>::name(type)));
    }

    setup.addInput("a", type);

    // The tests of one number read it twice.
    setup.addInput(comparison.whole != nullptr ? "b" : "a", type);
    setup.addOutput("value", BehaviorValue3D::Type::Bool);
    return std::make_unique<ComparisonOperation>(comparison);
}

std::unique_ptr<BehaviorOperation3D> BehaviorMath3D::makeEquality(BehaviorSetup3D& setup) {
    const BehaviorValue3D::Type type = setup.getInput("a");
    if (type == BehaviorValue3D::Type::Ref || type == BehaviorValue3D::Type::Custom) {
        setup.fail("compares numbers and booleans, and \"ref/eq\" compares references");
    }

    setup.addInput("a", type);
    setup.addInput("b", type);
    setup.addOutput("value", BehaviorValue3D::Type::Bool);
    return std::make_unique<BehaviorFunction3D>(compareNumbers);
}

std::unique_ptr<BehaviorOperation3D> BehaviorMath3D::makeReferenceEquality(BehaviorSetup3D& setup) {
    setup.addInput("a", BehaviorValue3D::Type::Ref);
    setup.addInput("b", BehaviorValue3D::Type::Ref);
    setup.addOutput("value", BehaviorValue3D::Type::Bool);

    // clang-format off
    return std::make_unique<BehaviorFunction3D>([](BehaviorCall3D& call) {
        const BehaviorReference3D left = call.getInput(0).reference;
        call.setOutput(0, BehaviorValue3D::fromBool(left == call.getInput(1).reference));
    });
    // clang-format on
}

std::unique_ptr<BehaviorOperation3D> BehaviorMath3D::makeSelect(BehaviorSetup3D& setup) {
    const BehaviorValue3D::Type type = setup.getInput("a");
    setup.addInput("condition", BehaviorValue3D::Type::Bool);
    setup.addInput("a", type);
    setup.addInput("b", type);
    setup.addOutput("value", type);
    return std::make_unique<BehaviorFunction3D>([](BehaviorCall3D& call) { call.setOutput(0, call.getInput(call.getInput(0).getBool() ? 1 : 2)); });
}

std::unique_ptr<BehaviorOperation3D> BehaviorMath3D::makeSwitch(BehaviorSetup3D& setup) {
    const BehaviorValue3D::Type type = setup.getInput("default");
    setup.addInput("selection", BehaviorValue3D::Type::Int);
    setup.addInput("default", type);
    std::vector<std::int32_t> cases;
    for (const std::int32_t value : setup.readInts("cases").value_or(std::vector<std::int32_t>())) {
        if (std::ranges::find(cases, value) == cases.end()) {
            setup.addInput(std::to_string(value), type);
            cases.push_back(value);
        }
    }

    setup.addOutput("value", type);
    return std::make_unique<SwitchOperation>(std::move(cases));
}

std::unique_ptr<BehaviorOperation3D> BehaviorMath3D::makeRandom(BehaviorSetup3D& setup) {
    setup.addOutput("value", BehaviorValue3D::Type::Float);

    // clang-format off
    return std::make_unique<BehaviorFunction3D>([](BehaviorCall3D& call) {
        // The upper 53 bits fill the digits of a double, which stays below 1.
        const std::uint64_t bits = call.getPlayer().getRandom().nextU64() >> 11U;
        call.setOutput(0, BehaviorValue3D::fromFloat(static_cast<double>(bits) * 0x1.0p-53));
    });
    // clang-format on
}

bool BehaviorMath3D::takes(Domain domain, BehaviorValue3D::Type type) noexcept {
    switch (domain) {
    case Domain::Number:
        return type == BehaviorValue3D::Type::Float;
    case Domain::Vector:
        return BehaviorValue3D::isVector(type);
    case Domain::Matrix:
        break;
    }

    return BehaviorValue3D::isFloat(type);
}

void BehaviorMath3D::compareNumbers(BehaviorCall3D& call) {
    const BehaviorValue3D left = call.getInput(0);
    const BehaviorValue3D& right = call.getInput(1);
    const std::size_t count = BehaviorValue3D::getCount(left.type);
    call.setOutput(0, BehaviorValue3D::fromBool(std::equal(left.numbers.begin(), left.numbers.begin() + static_cast<std::ptrdiff_t>(count), right.numbers.begin())));
}

void BehaviorMath3D::convert(BehaviorCall3D& call) {
    const double value = call.getInput(0).numbers[0];
    switch (call.getOutput(0).type) {
    case BehaviorValue3D::Type::Bool:
        call.setOutput(0, BehaviorValue3D::fromBool(!std::isnan(value) && value != 0.0));
        break;
    case BehaviorValue3D::Type::Int:
        call.setOutput(0, BehaviorValue3D::fromInt(toWhole(value)));
        break;
    default:
        call.setOutput(0, BehaviorValue3D::fromFloat(value));
        break;
    }
}

// The power of IEEE 754 gives 1 for a base of 1 and for a base of -1 with an endless exponent, where the graph takes `NaN`.
double BehaviorMath3D::power(double base, double exponent) noexcept {
    const bool unknown = std::isnan(exponent) || (std::isinf(exponent) && std::abs(base) == 1.0);
    return unknown ? std::numeric_limits<double>::quiet_NaN() : math::Math::pow(base, exponent);
}

std::int32_t BehaviorMath3D::wrap(std::int64_t value) noexcept {
    return std::bit_cast<std::int32_t>(static_cast<std::uint32_t>(static_cast<std::uint64_t>(value) & 0xFFFFFFFFU));
}

std::int32_t BehaviorMath3D::toWhole(double value) noexcept {
    if (!std::isfinite(value)) {
        return 0;
    }

    return wrap(static_cast<std::int64_t>(std::fmod(std::trunc(value), 0x1.0p32)));
}

const std::vector<BehaviorMath3D::Numeric>& BehaviorMath3D::getNumerics() {
    using Reals = std::array<double, 3>;
    using Wholes = std::array<std::int32_t, 3>;

    // clang-format off
    static const std::vector<Numeric> kNumerics{
        {"math/abs", 1, Domain::Matrix, [](const Reals& in) noexcept { return std::abs(in[0]); }, [](const Wholes& in) noexcept { return in[0] < 0 ? wrap(-static_cast<std::int64_t>(in[0])) : in[0]; }},
        {"math/sign", 1, Domain::Matrix, [](const Reals& in) noexcept { return in[0] < 0.0 ? -1.0 : in[0] > 0.0 ? 1.0 : in[0]; }, [](const Wholes& in) noexcept { return in[0] < 0 ? -1 : in[0] > 0 ? 1 : 0; }},
        {"math/trunc", 1, Domain::Matrix, [](const Reals& in) noexcept { return std::trunc(in[0]); }, nullptr},
        {"math/floor", 1, Domain::Matrix, [](const Reals& in) noexcept { return std::floor(in[0]); }, nullptr},
        {"math/ceil", 1, Domain::Matrix, [](const Reals& in) noexcept { return std::ceil(in[0]); }, nullptr},
        {"math/round", 1, Domain::Matrix, [](const Reals& in) noexcept { return std::round(in[0]); }, nullptr},
        {"math/fract", 1, Domain::Matrix, [](const Reals& in) noexcept { return in[0] - std::floor(in[0]); }, nullptr},
        {"math/neg", 1, Domain::Matrix, [](const Reals& in) noexcept { return -in[0]; }, [](const Wholes& in) noexcept { return wrap(-static_cast<std::int64_t>(in[0])); }},
        {"math/add", 2, Domain::Matrix, [](const Reals& in) noexcept { return in[0] + in[1]; }, [](const Wholes& in) noexcept { return wrap(static_cast<std::int64_t>(in[0]) + in[1]); }},
        {"math/sub", 2, Domain::Matrix, [](const Reals& in) noexcept { return in[0] - in[1]; }, [](const Wholes& in) noexcept { return wrap(static_cast<std::int64_t>(in[0]) - in[1]); }},
        {"math/mul", 2, Domain::Matrix, [](const Reals& in) noexcept { return in[0] * in[1]; }, [](const Wholes& in) noexcept { return wrap(static_cast<std::int64_t>(in[0]) * in[1]); }},
        {"math/div", 2, Domain::Matrix, [](const Reals& in) noexcept { return in[0] / in[1]; }, [](const Wholes& in) noexcept { return in[1] != 0 ? wrap(static_cast<std::int64_t>(in[0]) / in[1]) : 0; }},
        {"math/rem", 2, Domain::Matrix, [](const Reals& in) noexcept { return std::fmod(in[0], in[1]); }, [](const Wholes& in) noexcept { return in[1] != 0 ? wrap(static_cast<std::int64_t>(in[0]) % in[1]) : 0; }},
        {"math/min", 2, Domain::Matrix, [](const Reals& in) noexcept { return min(in[0], in[1]); }, [](const Wholes& in) noexcept { return std::min(in[0], in[1]); }},
        {"math/max", 2, Domain::Matrix, [](const Reals& in) noexcept { return max(in[0], in[1]); }, [](const Wholes& in) noexcept { return std::max(in[0], in[1]); }},
        {"math/clamp", 3, Domain::Matrix, [](const Reals& in) noexcept { return min(max(in[0], min(in[1], in[2])), max(in[1], in[2])); }, [](const Wholes& in) noexcept { return std::min(std::max(in[0], std::min(in[1], in[2])), std::max(in[1], in[2])); }},
        {"math/saturate", 1, Domain::Matrix, [](const Reals& in) noexcept { return min(max(in[0], 0.0), 1.0); }, nullptr},
        {"math/mix", 3, Domain::Matrix, [](const Reals& in) noexcept { return (1.0 - in[2]) * in[0] + in[2] * in[1]; }, nullptr},
        {"math/smoothStep", 3, Domain::Vector, [](const Reals& in) noexcept { const double share = min(max((in[2] - min(in[0], in[1])) / std::abs(in[1] - in[0]), 0.0), 1.0); return share * share * (3.0 - 2.0 * share); }, nullptr},
        {"math/rad", 1, Domain::Vector, [](const Reals& in) noexcept { return in[0] * std::numbers::pi / 180.0; }, nullptr},
        {"math/deg", 1, Domain::Vector, [](const Reals& in) noexcept { return in[0] * 180.0 / std::numbers::pi; }, nullptr},
        {"math/sin", 1, Domain::Vector, [](const Reals& in) noexcept { return math::Math::sin(in[0]); }, nullptr},
        {"math/cos", 1, Domain::Vector, [](const Reals& in) noexcept { return math::Math::cos(in[0]); }, nullptr},
        {"math/tan", 1, Domain::Vector, [](const Reals& in) noexcept { return math::Math::tan(in[0]); }, nullptr},
        {"math/asin", 1, Domain::Vector, [](const Reals& in) noexcept { return math::Math::asin(in[0]); }, nullptr},
        {"math/acos", 1, Domain::Vector, [](const Reals& in) noexcept { return math::Math::acos(in[0]); }, nullptr},
        {"math/atan", 1, Domain::Vector, [](const Reals& in) noexcept { return math::Math::atan2(in[0], 1.0); }, nullptr},
        {"math/atan2", 2, Domain::Vector, [](const Reals& in) noexcept { return math::Math::atan2(in[0], in[1]); }, nullptr},
        {"math/sinh", 1, Domain::Vector, [](const Reals& in) noexcept { return math::Math::sinh(in[0]); }, nullptr},
        {"math/cosh", 1, Domain::Vector, [](const Reals& in) noexcept { return math::Math::cosh(in[0]); }, nullptr},
        {"math/tanh", 1, Domain::Vector, [](const Reals& in) noexcept { return math::Math::tanh(in[0]); }, nullptr},
        {"math/asinh", 1, Domain::Vector, [](const Reals& in) noexcept { return math::Math::asinh(in[0]); }, nullptr},
        {"math/acosh", 1, Domain::Vector, [](const Reals& in) noexcept { return math::Math::acosh(in[0]); }, nullptr},
        {"math/atanh", 1, Domain::Vector, [](const Reals& in) noexcept { return math::Math::atanh(in[0]); }, nullptr},
        {"math/exp", 1, Domain::Vector, [](const Reals& in) noexcept { return math::Math::exp(in[0]); }, nullptr},
        {"math/log", 1, Domain::Vector, [](const Reals& in) noexcept { return math::Math::log(in[0]); }, nullptr},
        {"math/log2", 1, Domain::Vector, [](const Reals& in) noexcept { return math::Math::log2(in[0]); }, nullptr},
        {"math/log10", 1, Domain::Vector, [](const Reals& in) noexcept { return math::Math::log10(in[0]); }, nullptr},
        {"math/sqrt", 1, Domain::Vector, [](const Reals& in) noexcept { return std::sqrt(in[0]); }, nullptr},
        {"math/cbrt", 1, Domain::Vector, [](const Reals& in) noexcept { return math::Math::cbrt(in[0]); }, nullptr},
        {"math/pow", 2, Domain::Vector, [](const Reals& in) noexcept { return power(in[0], in[1]); }, nullptr},
        {"math/not", 1, Domain::Vector, nullptr, [](const Wholes& in) noexcept { return ~in[0]; }},
        {"math/and", 2, Domain::Vector, nullptr, [](const Wholes& in) noexcept { return in[0] & in[1]; }},
        {"math/or", 2, Domain::Vector, nullptr, [](const Wholes& in) noexcept { return in[0] | in[1]; }},
        {"math/xor", 2, Domain::Vector, nullptr, [](const Wholes& in) noexcept { return in[0] ^ in[1]; }},
        {"math/asr", 2, Domain::Number, nullptr, [](const Wholes& in) noexcept { return in[0] >> (in[1] & 31); }},
        {"math/lsl", 2, Domain::Number, nullptr, [](const Wholes& in) noexcept { return wrap(static_cast<std::int64_t>(static_cast<std::uint64_t>(std::bit_cast<std::uint32_t>(in[0])) << static_cast<std::uint32_t>(in[1] & 31))); }},
        {"math/clz", 1, Domain::Number, nullptr, [](const Wholes& in) noexcept { return std::countl_zero(std::bit_cast<std::uint32_t>(in[0])); }},
        {"math/ctz", 1, Domain::Number, nullptr, [](const Wholes& in) noexcept { return std::countr_zero(std::bit_cast<std::uint32_t>(in[0])); }},
        {"math/popcnt", 1, Domain::Number, nullptr, [](const Wholes& in) noexcept { return std::popcount(std::bit_cast<std::uint32_t>(in[0])); }},
    };
    // clang-format on
    return kNumerics;
}

const std::vector<BehaviorMath3D::Comparison>& BehaviorMath3D::getComparisons() {
    // clang-format off
    static const std::vector<Comparison> kComparisons{
        {"math/lt", [](double left, double right) noexcept { return left < right; }, [](std::int32_t left, std::int32_t right) noexcept { return left < right; }},
        {"math/le", [](double left, double right) noexcept { return left <= right; }, [](std::int32_t left, std::int32_t right) noexcept { return left <= right; }},
        {"math/gt", [](double left, double right) noexcept { return left > right; }, [](std::int32_t left, std::int32_t right) noexcept { return left > right; }},
        {"math/ge", [](double left, double right) noexcept { return left >= right; }, [](std::int32_t left, std::int32_t right) noexcept { return left >= right; }},
        {"math/isNaN", [](double left, double) noexcept { return std::isnan(left); }, nullptr},
        {"math/isInf", [](double left, double) noexcept { return std::isinf(left); }, nullptr},
    };
    // clang-format on
    return kComparisons;
}

} // namespace haylen::nodes3d
