#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/nodes/BehaviorCall3D.hpp"
#include "haylen/3d/nodes/BehaviorGraph3D.hpp"
#include "haylen/3d/nodes/BehaviorOperation3D.hpp"
#include "haylen/3d/nodes/BehaviorOperations3D.hpp"
#include "haylen/3d/nodes/BehaviorPlayer3D.hpp"
#include "haylen/3d/nodes/BehaviorSetup3D.hpp"
#include "haylen/3d/nodes/BehaviorValue3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Json.hpp"
#include "support/BehaviorGraphBuilder.hpp"
#include "support/RecordingBehaviorTarget.hpp"

namespace haylen::nodes3d {

// Evaluates the operations of behavior graphs that have no flows, each in a graph that hands its output to an event as it starts.
class BehaviorOperations3DTest : public ::testing::Test {
  protected:
    using Type = BehaviorValue3D::Type;
    using Value = BehaviorValue3D;
    using Input = std::pair<std::string_view, Value>;

    static constexpr double kNan = std::numeric_limits<double>::quiet_NaN();
    static constexpr double kInf = std::numeric_limits<double>::infinity();
    static constexpr double kHalfRoot = std::numbers::sqrt2 / 2.0;

    // An operation with its inputs and the value that its output takes.
    struct Case {
        std::string_view operation;
        std::vector<Input> inputs;
        Value expected;
        std::string_view output = "value";
    };

    // Halves a number, as an operation that a plugin adds.
    class HalfOperation final : public BehaviorOperation3D {
      public:
        void evaluate(BehaviorCall3D& call) const override {
            call.setOutput(0, BehaviorValue3D::fromFloat(call.getInput(0).getFloat() * 0.5));
        }
    };

    [[nodiscard]] static Value real(double value) {
        return Value::fromFloat(value);
    }
    [[nodiscard]] static Value whole(std::int32_t value) {
        return Value::fromInt(value);
    }
    [[nodiscard]] static Value flag(bool value) {
        return Value::fromBool(value);
    }
    [[nodiscard]] static Value make(Type type, std::initializer_list<double> numbers) {
        Value value = Value::getZero(type);
        std::size_t index = 0;
        for (const double number : numbers) {
            value.numbers.at(index++) = number;
        }

        return value;
    }
    [[nodiscard]] static Value vec2(double x, double y) {
        return make(Type::Float2, {x, y});
    }
    [[nodiscard]] static Value vec3(double x, double y, double z) {
        return make(Type::Float3, {x, y, z});
    }
    [[nodiscard]] static Value vec4(double x, double y, double z, double w) {
        return make(Type::Float4, {x, y, z, w});
    }

    // The output of the operation, whose type is the one that the test expects.
    [[nodiscard]] static Value evaluate(const Case& test, const core::Json& configuration = core::Json::object()) {
        test::BehaviorGraphBuilder builder;
        const std::size_t node = builder.add(test.operation);
        for (const auto& [id, value] : configuration.items()) {
            builder.configure(node, id, value);
        }

        for (const auto& [id, value] : test.inputs) {
            builder.set(node, id, value);
        }

        const std::size_t start = builder.add("event/onStart");
        builder.flow(start, "out", builder.addReport(node, test.output, test.expected.type));
        test::RecordingBehaviorTarget target;
        BehaviorPlayer3D player(builder.compile(), target);
        player.update(0.0);
        EXPECT_EQ(player.getProblem(), "");
        if (target.sent.size() != 1) {
            ADD_FAILURE() << "The graph sent " << target.sent.size() << " events.";
            return {};
        }

        return target.sent[0].values.at(0);
    }

    static void expectValue(const Value& actual, const Value& expected) {
        ASSERT_EQ(actual.type, expected.type);
        for (std::size_t index = 0; index < Value::getCount(expected.type); ++index) {
            const double wanted = expected.numbers[index];
            const double found = actual.numbers[index];
            if (std::isfinite(wanted)) {
                EXPECT_NEAR(found, wanted, std::max(1e-6, std::abs(wanted) * 1e-12)) << "at " << index;
            } else {
                EXPECT_TRUE(std::isnan(wanted) ? std::isnan(found) : found == wanted) << "at " << index << " the value is " << found << " and " << wanted << " is expected.";
            }
        }
    }

    static void expectCases(const std::vector<Case>& cases) {
        for (const Case& test : cases) {
            SCOPED_TRACE(std::string(test.operation) + " " + std::string(test.output));
            expectValue(evaluate(test), test.expected);
        }
    }

    static void expectRefused(const Case& test, std::string_view problem, const core::Json& configuration = core::Json::object()) {
        SCOPED_TRACE(test.operation);
        try {
            static_cast<void>(evaluate(test, configuration));
            FAIL() << "The graph compiled.";
        } catch (const std::invalid_argument& error) {
            EXPECT_NE(std::string_view(error.what()).find(problem), std::string_view::npos) << error.what();
        }
    }
};

TEST_F(BehaviorOperations3DTest, GivesTheConstants) {
    expectCases({
        {"math/E", {}, real(std::numbers::e)},
        {"math/Pi", {}, real(std::numbers::pi)},
        {"math/Tau", {}, real(2.0 * std::numbers::pi)},
        {"math/Inf", {}, real(kInf)},
        {"math/NaN", {}, real(kNan)},
    });
}

// The arithmetic works on each number of a vector and a matrix, wraps whole numbers of 32 bits and gives 0 for a division of a whole number by 0.
TEST_F(BehaviorOperations3DTest, CountsWithNumbersVectorsAndWholeNumbers) {
    constexpr std::int32_t kLowest = std::numeric_limits<std::int32_t>::min();
    constexpr std::int32_t kHighest = std::numeric_limits<std::int32_t>::max();
    expectCases({
        {"math/abs", {{"a", vec3(-1.5, 2.0, -0.0)}}, vec3(1.5, 2.0, 0.0)}, {"math/abs", {{"a", whole(kLowest)}}, whole(kLowest)}, {"math/sign", {{"a", vec3(-3.0, 0.0, 4.0)}}, vec3(-1.0, 0.0, 1.0)}, {"math/sign", {{"a", whole(-7)}}, whole(-1)}, {"math/trunc", {{"a", vec2(-1.7, 1.7)}}, vec2(-1.0, 1.0)}, {"math/floor", {{"a", vec2(-1.2, 1.7)}}, vec2(-2.0, 1.0)}, {"math/ceil", {{"a", vec2(-1.7, 1.2)}}, vec2(-1.0, 2.0)}, {"math/round", {{"a", vec2(-1.5, 2.5)}}, vec2(-2.0, 3.0)}, {"math/fract", {{"a", vec2(-0.25, 1.75)}}, vec2(0.75, 0.75)}, {"math/neg", {{"a", whole(kLowest)}}, whole(kLowest)}, {"math/neg", {{"a", vec2(1.0, -2.0)}}, vec2(-1.0, 2.0)}, {"math/add", {{"a", whole(kHighest)}, {"b", whole(1)}}, whole(kLowest)}, {"math/add", {{"a", make(Type::Float2x2, {1.0, 2.0, 3.0, 4.0})}, {"b", make(Type::Float2x2, {10.0, 20.0, 30.0, 40.0})}}, make(Type::Float2x2, {11.0, 22.0, 33.0, 44.0})}, {"math/sub", {{"a", whole(kLowest)}, {"b", whole(1)}}, whole(kHighest)}, {"math/mul", {{"a", whole(65536)}, {"b", whole(65536)}}, whole(0)}, {"math/mul", {{"a", vec2(2.0, 3.0)}, {"b", vec2(4.0, -5.0)}}, vec2(8.0, -15.0)}, {"math/div", {{"a", whole(-7)}, {"b", whole(2)}}, whole(-3)}, {"math/div", {{"a", whole(kLowest)}, {"b", whole(-1)}}, whole(kLowest)}, {"math/div", {{"a", whole(5)}, {"b", whole(0)}}, whole(0)}, {"math/div", {{"a", real(1.0)}, {"b", real(0.0)}}, real(kInf)}, {"math/rem", {{"a", whole(-7)}, {"b", whole(3)}}, whole(-1)}, {"math/rem", {{"a", whole(7)}, {"b", whole(0)}}, whole(0)}, {"math/rem", {{"a", real(-7.5)}, {"b", real(2.0)}}, real(-1.5)}, {"math/min", {{"a", real(kNan)}, {"b", real(1.0)}}, real(kNan)}, {"math/min", {{"a", whole(3)}, {"b", whole(-4)}}, whole(-4)}, {"math/max", {{"a", vec2(1.0, 5.0)}, {"b", vec2(2.0, 4.0)}}, vec2(2.0, 5.0)}, {"math/clamp", {{"a", real(9.0)}, {"b", real(3.0)}, {"c", real(1.0)}}, real(3.0)}, {"math/clamp", {{"a", whole(-9)}, {"b", whole(-3)}, {"c", whole(4)}}, whole(-3)}, {"math/saturate", {{"a", vec3(-0.5, 0.5, 1.5)}}, vec3(0.0, 0.5, 1.0)}, {"math/mix", {{"a", vec2(0.0, 10.0)}, {"b", vec2(10.0, 20.0)}, {"c", vec2(0.25, 0.5)}}, vec2(2.5, 15.0)}, {"math/smoothStep", {{"a", real(0.0)}, {"b", real(2.0)}, {"c", real(0.5)}}, real(0.15625)},
    });
}

TEST_F(BehaviorOperations3DTest, TakesTheFunctionsOfAngles) {
    constexpr double kPi = std::numbers::pi;
    expectCases({
        {"math/rad", {{"a", real(180.0)}}, real(kPi)},
        {"math/deg", {{"a", real(kPi / 2.0)}}, real(90.0)},
        {"math/sin", {{"a", vec2(0.0, kPi / 2.0)}}, vec2(0.0, 1.0)},
        {"math/cos", {{"a", vec2(0.0, kPi)}}, vec2(1.0, -1.0)},
        {"math/tan", {{"a", real(kPi / 4.0)}}, real(1.0)},
        {"math/asin", {{"a", vec2(1.0, 2.0)}}, vec2(kPi / 2.0, kNan)},
        {"math/acos", {{"a", real(-1.0)}}, real(kPi)},
        {"math/atan", {{"a", real(1.0)}}, real(kPi / 4.0)},
        {"math/atan2", {{"a", real(1.0)}, {"b", real(-1.0)}}, real(0.75 * kPi)},
        {"math/sinh", {{"a", real(1.0)}}, real(1.1752011936)},
        {"math/cosh", {{"a", real(1.0)}}, real(1.5430806348)},
        {"math/tanh", {{"a", real(1.0)}}, real(0.7615941559)},
        {"math/asinh", {{"a", real(1.1752011936)}}, real(1.0)},
        {"math/acosh", {{"a", real(1.5430806348)}}, real(1.0)},
        {"math/atanh", {{"a", real(0.7615941559)}}, real(1.0)},
    });
}

TEST_F(BehaviorOperations3DTest, TakesPowersAndLogarithms) {
    expectCases({
        {"math/exp", {{"a", real(1.0)}}, real(std::numbers::e)},
        {"math/log", {{"a", real(-1.0)}}, real(kNan)},
        {"math/log2", {{"a", real(8.0)}}, real(3.0)},
        {"math/log10", {{"a", real(1000.0)}}, real(3.0)},
        {"math/sqrt", {{"a", vec2(9.0, -1.0)}}, vec2(3.0, kNan)},
        {"math/cbrt", {{"a", real(-27.0)}}, real(-3.0)},
        {"math/pow", {{"a", real(2.0)}, {"b", real(10.0)}}, real(1024.0)},
        {"math/pow", {{"a", real(1.0)}, {"b", real(kNan)}}, real(kNan)},
        {"math/pow", {{"a", real(-1.0)}, {"b", real(kInf)}}, real(kNan)},
        {"math/pow", {{"a", real(kNan)}, {"b", real(0.0)}}, real(1.0)},
    });
}

TEST_F(BehaviorOperations3DTest, ComparesValues) {
    expectCases({
        {"math/eq", {{"a", vec3(1.0, 2.0, 3.0)}, {"b", vec3(1.0, 2.0, 3.0)}}, flag(true)},
        {"math/eq", {{"a", real(kNan)}, {"b", real(kNan)}}, flag(false)},
        {"math/eq", {{"a", flag(true)}, {"b", flag(false)}}, flag(false)},
        {"math/lt", {{"a", whole(1)}, {"b", whole(2)}}, flag(true)},
        {"math/le", {{"a", real(2.0)}, {"b", real(2.0)}}, flag(true)},
        {"math/gt", {{"a", real(kNan)}, {"b", real(2.0)}}, flag(false)},
        {"math/ge", {{"a", whole(1)}, {"b", whole(2)}}, flag(false)},
        {"math/isNaN", {{"a", real(kNan)}}, flag(true)},
        {"math/isInf", {{"a", real(-kInf)}}, flag(true)},
        {"math/select", {{"condition", flag(false)}, {"a", vec2(1.0, 2.0)}, {"b", vec2(3.0, 4.0)}}, vec2(3.0, 4.0)},
    });
    const Case choice{"math/switch", {{"selection", whole(5)}, {"default", real(1.0)}, {"3", real(2.0)}, {"5", real(4.0)}}, real(4.0)};
    expectValue(evaluate(choice, {{"cases", {3, 5, 3}}}), real(4.0));
    expectValue(evaluate(choice, {{"cases", {3}}}), real(1.0));
}

TEST_F(BehaviorOperations3DTest, WorksOnBits) {
    expectCases({
        {"math/not", {{"a", whole(0)}}, whole(-1)},
        {"math/not", {{"a", flag(true)}}, flag(false)},
        {"math/and", {{"a", whole(12)}, {"b", whole(10)}}, whole(8)},
        {"math/or", {{"a", flag(false)}, {"b", flag(true)}}, flag(true)},
        {"math/xor", {{"a", whole(12)}, {"b", whole(10)}}, whole(6)},
        {"math/asr", {{"a", whole(-8)}, {"b", whole(33)}}, whole(-4)},
        {"math/lsl", {{"a", whole(1)}, {"b", whole(31)}}, whole(std::numeric_limits<std::int32_t>::min())},
        {"math/clz", {{"a", whole(1)}}, whole(31)},
        {"math/ctz", {{"a", whole(0)}}, whole(32)},
        {"math/popcnt", {{"a", whole(-1)}}, whole(32)},
    });
}

TEST_F(BehaviorOperations3DTest, ConvertsTypes) {
    expectCases({
        {"type/boolToInt", {{"a", flag(true)}}, whole(1)},
        {"type/boolToFloat", {{"a", flag(true)}}, real(1.0)},
        {"type/intToBool", {{"a", whole(-3)}}, flag(true)},
        {"type/intToFloat", {{"a", whole(-3)}}, real(-3.0)},
        {"type/floatToBool", {{"a", real(kNan)}}, flag(false)},
        {"type/floatToInt", {{"a", real(-3.9)}}, whole(-3)},
        {"type/floatToInt", {{"a", real(4294967299.5)}}, whole(3)},
        {"type/floatToInt", {{"a", real(kInf)}}, whole(0)},
    });
}

TEST_F(BehaviorOperations3DTest, WorksOnVectors) {
    constexpr double kQuarter = std::numbers::pi / 2.0;
    expectCases({
        {"math/length", {{"a", vec2(3.0, 4.0)}}, real(5.0)},
        {"math/length", {{"a", vec2(3e200, 4e200)}}, real(5e200)},
        {"math/normalize", {{"a", vec3(0.0, 3.0, 4.0)}}, vec3(0.0, 0.6, 0.8)},
        {"math/normalize", {{"a", vec3(0.0, 0.0, 0.0)}}, vec3(0.0, 0.0, 0.0)},
        {"math/normalize", {{"a", vec3(0.0, 0.0, 0.0)}}, flag(false), "isValid"},
        {"math/dot", {{"a", vec3(1.0, 2.0, 3.0)}, {"b", vec3(4.0, 5.0, 6.0)}}, real(32.0)},
        {"math/cross", {{"a", vec3(1.0, 0.0, 0.0)}, {"b", vec3(0.0, 1.0, 0.0)}}, vec3(0.0, 0.0, 1.0)},
        {"math/rotate2D", {{"a", vec2(1.0, 0.0)}, {"angle", real(kQuarter)}}, vec2(0.0, 1.0)},
        {"math/rotate3D", {{"a", vec3(1.0, 0.0, 0.0)}, {"rotation", vec4(0.0, 0.0, kHalfRoot, kHalfRoot)}}, vec3(0.0, 1.0, 0.0)},
        {"math/slerp", {{"a", vec2(1.0, 0.0)}, {"b", vec2(0.0, 3.0)}, {"c", real(0.5)}}, vec2(2.0 * kHalfRoot, 2.0 * kHalfRoot)},
        {"math/slerp", {{"a", vec3(0.0, 0.0, 0.0)}, {"b", vec3(0.0, 4.0, 0.0)}, {"c", real(0.25)}}, vec3(0.0, 1.0, 0.0)},
        {"math/combine3", {{"a", real(1.0)}, {"b", real(2.0)}, {"c", real(3.0)}}, vec3(1.0, 2.0, 3.0)},
        {"math/extract4", {{"a", vec4(1.0, 2.0, 3.0, 4.0)}}, real(3.0), "2"},
        {"math/extract2x2", {{"a", make(Type::Float2x2, {1.0, 2.0, 3.0, 4.0})}}, real(2.0), "1"},
    });
}

// The matrices hold their columns one after another, and a matrix without an inverse gives zeros and says so.
TEST_F(BehaviorOperations3DTest, WorksOnMatrices) {
    const Value matrix = make(Type::Float2x2, {4.0, 2.0, 7.0, 6.0});
    const Value placed = make(Type::Float4x4, {0.0, 2.0, 0.0, 0.0, -3.0, 0.0, 0.0, 0.0, 0.0, 0.0, 4.0, 0.0, 5.0, 6.0, 7.0, 1.0});
    const Value turn = vec4(0.0, 0.0, kHalfRoot, kHalfRoot);
    expectCases({
        {"math/transpose", {{"a", matrix}}, make(Type::Float2x2, {4.0, 7.0, 2.0, 6.0})},
        {"math/determinant", {{"a", matrix}}, real(10.0)},
        {"math/determinant", {{"a", placed}}, real(24.0)},
        {"math/inverse", {{"a", matrix}}, make(Type::Float2x2, {0.6, -0.2, -0.7, 0.4})},
        {"math/inverse", {{"a", make(Type::Float2x2, {1.0, 2.0, 2.0, 4.0})}}, make(Type::Float2x2, {0.0, 0.0, 0.0, 0.0})},
        {"math/inverse", {{"a", make(Type::Float2x2, {1.0, 2.0, 2.0, 4.0})}}, flag(false), "isValid"},
        {"math/matMul", {{"a", matrix}, {"b", make(Type::Float2x2, {0.0, 1.0, 1.0, 0.0})}}, make(Type::Float2x2, {7.0, 6.0, 4.0, 2.0})},
        {"math/transform", {{"a", vec2(1.0, 10.0)}, {"b", matrix}}, vec2(74.0, 62.0)},
        {"math/matCompose", {{"translation", vec3(5.0, 6.0, 7.0)}, {"rotation", turn}, {"scale", vec3(2.0, 3.0, 4.0)}}, placed},
        {"math/matDecompose", {{"a", placed}}, vec3(5.0, 6.0, 7.0), "translation"},
        {"math/matDecompose", {{"a", placed}}, turn, "rotation"},
        {"math/matDecompose", {{"a", placed}}, vec3(2.0, 3.0, 4.0), "scale"},
    });
}

TEST_F(BehaviorOperations3DTest, WorksOnQuaternions) {
    constexpr double kQuarter = std::numbers::pi / 2.0;
    const Value aroundZ = vec4(0.0, 0.0, kHalfRoot, kHalfRoot);
    const Value aroundX = vec4(kHalfRoot, 0.0, 0.0, kHalfRoot);
    const Value none = vec4(0.0, 0.0, 0.0, 1.0);
    const double sine = std::sin(kQuarter / 4.0);
    const double cosine = std::cos(kQuarter / 4.0);
    expectCases({
        {"math/quatConjugate", {{"a", aroundZ}}, vec4(0.0, 0.0, -kHalfRoot, kHalfRoot)},
        {"math/quatMul", {{"a", aroundZ}, {"b", aroundX}}, vec4(0.5, 0.5, 0.5, 0.5)},
        {"math/quatAngleBetween", {{"a", none}, {"b", aroundZ}}, real(kQuarter)},
        {"math/quatFromAxisAngle", {{"axis", vec3(0.0, 0.0, 1.0)}, {"angle", real(kQuarter)}}, aroundZ},
        {"math/quatToAxisAngle", {{"a", aroundX}}, vec3(1.0, 0.0, 0.0), "axis"},
        {"math/quatToAxisAngle", {{"a", aroundX}}, real(kQuarter), "angle"},
        {"math/quatFromDirections", {{"a", vec3(1.0, 0.0, 0.0)}, {"b", vec3(0.0, 1.0, 0.0)}}, aroundZ},
        {"math/quatFromUpForward", {{"up", vec3(0.0, 1.0, 0.0)}, {"forward", vec3(0.0, 0.0, 1.0)}}, none},
        {"math/quatSlerp", {{"a", none}, {"b", aroundZ}, {"c", real(0.5)}}, vec4(0.0, 0.0, sine, cosine)},
        {"math/quatFromAngles", {{"x", real(kQuarter)}, {"y", real(0.0)}, {"z", real(0.0)}}, aroundX},
    });

    // The angles turn around the axes of the object, so the order of the axes matters.
    const Case angles{"math/quatFromAngles", {{"x", real(kQuarter)}, {"y", real(0.0)}, {"z", real(kQuarter)}}, none};
    expectValue(evaluate(angles, {{"order", "zxy"}}), vec4(0.5, 0.5, 0.5, 0.5));
    expectValue(evaluate(angles, {{"order", "xyz"}}), vec4(0.5, -0.5, 0.5, 0.5));
}

// White has the lightness 1 and no chroma, and a color comes back through its lightness, chroma and hue.
TEST_F(BehaviorOperations3DTest, ConvertsColorsThroughOkLCh) {
    expectCases({
        {"math/rgbToOkLCh", {{"r", real(1.0)}, {"g", real(1.0)}, {"b", real(1.0)}}, real(1.0), "l"},
        {"math/rgbToOkLCh", {{"r", real(1.0)}, {"g", real(1.0)}, {"b", real(1.0)}}, real(0.0), "c"},
    });
    const std::vector<Input> color{{"r", real(0.8)}, {"g", real(0.3)}, {"b", real(0.1)}};
    std::vector<Input> converted;
    for (const std::string_view part : {"l", "c", "h"}) {
        converted.emplace_back(part, evaluate({"math/rgbToOkLCh", color, real(0.0), part}));
    }

    for (const auto& [part, value] : color) {
        EXPECT_NEAR(evaluate({"math/rgbFromOkLCh", converted, real(0.0), part}).getFloat(), value.getFloat(), 1e-4) << part;
    }
}

TEST_F(BehaviorOperations3DTest, RefusesValuesOfOtherTypes) {
    expectRefused({"math/sin", {{"a", whole(1)}}, whole(0)}, "does not work on values of the type \"int\"");
    expectRefused({"math/lt", {{"a", vec2(1.0, 2.0)}, {"b", vec2(1.0, 2.0)}}, flag(false)}, "does not compare values of the type \"float2\"");
    expectRefused({"math/add", {{"a", real(1.0)}}, real(0.0)}, "lacks its input \"b\"");
    expectRefused({"math/add", {{"a", real(1.0)}, {"b", whole(1)}}, real(0.0)}, "takes a value of the type \"int\" in its input \"b\", which needs the type \"float\"");
    expectRefused({"math/length", {{"a", whole(1)}}, real(0.0)}, "works on vectors and not on values of the type \"int\"");
    expectRefused({"math/determinant", {{"a", vec3(1.0, 2.0, 3.0)}}, real(0.0)}, "needs a matrix and takes a value of the type \"float3\"");
}

// The random numbers of a player come from its seed, stay the same between two activations and lie from 0 to below 1.
TEST_F(BehaviorOperations3DTest, DrawsRandomNumbersFromTheSeed) {
    test::BehaviorGraphBuilder builder;
    const std::size_t random = builder.add("math/random");
    const std::size_t tick = builder.add("event/onTick");
    builder.flow(tick, "out", builder.addReport(random, "value", Type::Float));
    const std::shared_ptr<const BehaviorGraph3D> graph = builder.compile();
    test::RecordingBehaviorTarget first;
    test::RecordingBehaviorTarget second;
    BehaviorPlayer3D player(graph, first, {.seed = 7});
    BehaviorPlayer3D twin(graph, second, {.seed = 7});
    for (int frame = 0; frame < 100; ++frame) {
        player.update(0.01);
        twin.update(0.01);
    }

    ASSERT_EQ(first.sent.size(), 100U);
    ASSERT_EQ(second.sent.size(), 100U);
    for (std::size_t index = 0; index < first.sent.size(); ++index) {
        const double value = first.sent[index].values.at(0).getFloat();
        EXPECT_GE(value, 0.0);
        EXPECT_LT(value, 1.0);
        EXPECT_EQ(value, second.sent[index].values.at(0).getFloat());
    }

    EXPECT_NE(first.sent[0].values[0].getFloat(), first.sent[1].values[0].getFloat());
}

// An operation of an extension that a plugin defines runs like those of the engine until its connection ends, while the graphs that hold it keep it.
TEST_F(BehaviorOperations3DTest, RunsTheOperationsOfPlugins) {
    BehaviorOperations3D operations;
    // clang-format off
    const BehaviorOperations3D::Factory factory = [](BehaviorSetup3D& setup) {
        setup.addInput("a", BehaviorValue3D::Type::Float);
        setup.addOutput("value", BehaviorValue3D::Type::Float);
        return std::make_unique<HalfOperation>();
    };
    // clang-format on
    core::Connection connection = operations.add("EXT_half", "test/half", factory);
    EXPECT_THROW(static_cast<void>(operations.add("EXT_half", "test/half", factory)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(operations.add("", "test/half", factory)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(operations.add("EXT_half", "half", factory)), std::invalid_argument);

    test::BehaviorGraphBuilder builder;
    builder.declare("test/half", "EXT_half", {{"a", Type::Float}}, {{"value", Type::Float}});
    const std::size_t half = builder.add("test/half", "EXT_half");
    builder.set(half, "a", real(3.0));
    const std::size_t start = builder.add("event/onStart");
    builder.flow(start, "out", builder.addReport(half, "value", Type::Float));
    const std::shared_ptr<const BehaviorGraph3D> graph = BehaviorGraph3D::compile(builder.getData(), operations);
    connection.disconnect();
    EXPECT_EQ(operations.find("EXT_half", "test/half"), nullptr);

    test::RecordingBehaviorTarget target;
    BehaviorPlayer3D player(graph, target);
    player.update(0.0);
    ASSERT_EQ(target.sent.size(), 1U);
    EXPECT_EQ(target.sent[0].values.at(0).getFloat(), 1.5);
}

// Whoever keeps compiled graphs compiles them again once the version changed, and the end of the registry leaves only the operations of the engine.
TEST_F(BehaviorOperations3DTest, KeepsTheOperationsOfTheEngineWhenItRemovesTheOthers) {
    BehaviorOperations3D operations;
    const std::uint64_t first = operations.getVersion();
    // clang-format off
    core::Connection connection = operations.add("EXT_half", "test/half", [](BehaviorSetup3D&) {
        return std::make_unique<HalfOperation>();
    });
    // clang-format on
    const std::uint64_t second = operations.getVersion();
    EXPECT_NE(second, first);
    operations.removeAdded();
    EXPECT_NE(operations.getVersion(), second);
    EXPECT_FALSE(connection.isConnected());
    EXPECT_EQ(operations.find("EXT_half", "test/half"), nullptr);
    EXPECT_NE(operations.find({}, "math/add"), nullptr);
}

} // namespace haylen::nodes3d
