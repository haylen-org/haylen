#include "3d/nodes/BehaviorVectors3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <string>
#include <vector>

#include "3d/nodes/BehaviorFunction3D.hpp"
#include "haylen/core/EnumNames.hpp"

namespace haylen::nodes3d {

// The rotation of three angles around the axes of the turning object, one axis after another.
class BehaviorVectors3D::AnglesOperation final : public BehaviorOperation3D {
  public:
    explicit AnglesOperation(const std::array<std::size_t, 3>& value) noexcept : axes(value) {}

    void evaluate(BehaviorCall3D& call) const override {
        BehaviorValue3D result = makeQuaternion({}, 1.0);
        for (const std::size_t axis : axes) {
            const double half = 0.5 * call.getInput(axis).getFloat();
            Vector imaginary{};
            imaginary[axis] = math::Math::sin(half);
            result = multiplyQuaternions(result, makeQuaternion(imaginary, math::Math::cos(half)));
        }

        call.setOutput(0, result);
    }

  private:
    std::array<std::size_t, 3> axes{};
};

void BehaviorVectors3D::addTo(BehaviorOperations3D& operations) {
    operations.addBuiltIn({}, "math/length", makeLength);
    operations.addBuiltIn({}, "math/normalize", makeNormalize);
    operations.addBuiltIn({}, "math/dot", makeDot);
    operations.addBuiltIn({}, "math/transform", makeTransform);
    operations.addBuiltIn({}, "math/slerp", makeSlerp);
    operations.addBuiltIn({}, "math/transpose", makeTranspose);
    operations.addBuiltIn({}, "math/determinant", makeDeterminant);
    operations.addBuiltIn({}, "math/inverse", makeInverse);
    operations.addBuiltIn({}, "math/matMul", makeMultiply);
    operations.addBuiltIn({}, "math/quatFromAngles", makeFromAngles);

    // clang-format off
    addFunction(operations, "math/cross", [](BehaviorCall3D& call) {
        call.setOutput(0, makeVector(cross(readVector(call.getInput(0)), readVector(call.getInput(1)))));
    }, {{Type::Float3, "a"}, {Type::Float3, "b"}}, {{Type::Float3, "value"}});
    addFunction(operations, "math/quatConjugate", [](BehaviorCall3D& call) {
        const BehaviorValue3D& value = call.getInput(0);
        call.setOutput(0, makeQuaternion(scale(readVector(value), -1.0), value.numbers[3]));
    }, {{Type::Float4, "a"}}, {{Type::Float4, "value"}});
    addFunction(operations, "math/quatMul", [](BehaviorCall3D& call) {
        call.setOutput(0, multiplyQuaternions(call.getInput(0), call.getInput(1)));
    }, {{Type::Float4, "a"}, {Type::Float4, "b"}}, {{Type::Float4, "value"}});
    addFunction(operations, "math/quatAngleBetween", [](BehaviorCall3D& call) {
        const BehaviorValue3D& left = call.getInput(0);
        const BehaviorValue3D& right = call.getInput(1);
        const double cosine = dot(readVector(left), readVector(right)) + left.numbers[3] * right.numbers[3];

        // The product of two unit quaternions rounds past 1, where the arccosine has no value.
        call.setOutput(0, BehaviorValue3D::fromFloat(2.0 * math::Math::acos(std::clamp(cosine, -1.0, 1.0))));
    }, {{Type::Float4, "a"}, {Type::Float4, "b"}}, {{Type::Float, "value"}});
    addFunction(operations, "math/quatFromAxisAngle", [](BehaviorCall3D& call) {
        const double half = 0.5 * call.getInput(1).getFloat();
        call.setOutput(0, makeQuaternion(scale(readVector(call.getInput(0)), math::Math::sin(half)), math::Math::cos(half)));
    }, {{Type::Float3, "axis"}, {Type::Float, "angle"}}, {{Type::Float4, "value"}});
    addFunction(operations, "math/quatSlerp", [](BehaviorCall3D& call) {
        call.setOutput(0, call.getInput(0).interpolate(call.getInput(1), call.getInput(2).getFloat(), true));
    }, {{Type::Float4, "a"}, {Type::Float4, "b"}, {Type::Float, "c"}}, {{Type::Float4, "value"}});
    // clang-format on

    addFunction(operations, "math/rotate2D", rotate2D, {{Type::Float2, "a"}, {Type::Float, "angle"}}, {{Type::Float2, "value"}});
    addFunction(operations, "math/rotate3D", rotate3D, {{Type::Float3, "a"}, {Type::Float4, "rotation"}}, {{Type::Float3, "value"}});
    addFunction(operations, "math/matCompose", compose, {{Type::Float3, "translation"}, {Type::Float4, "rotation"}, {Type::Float3, "scale"}}, {{Type::Float4x4, "value"}});
    addFunction(operations, "math/matDecompose", decompose, {{Type::Float4x4, "a"}}, {{Type::Float3, "translation"}, {Type::Float4, "rotation"}, {Type::Float3, "scale"}});
    addFunction(operations, "math/quatToAxisAngle", toAxisAngle, {{Type::Float4, "a"}}, {{Type::Float3, "axis"}, {Type::Float, "angle"}});
    addFunction(operations, "math/quatFromDirections", fromDirections, {{Type::Float3, "a"}, {Type::Float3, "b"}}, {{Type::Float4, "value"}});
    addFunction(operations, "math/quatFromUpForward", fromUpForward, {{Type::Float3, "up"}, {Type::Float3, "forward"}}, {{Type::Float4, "value"}});
    addFunction(operations, "math/rgbToOkLCh", rgbToOkLCh, {{Type::Float, "r"}, {Type::Float, "g"}, {Type::Float, "b"}}, {{Type::Float, "l"}, {Type::Float, "c"}, {Type::Float, "h"}});
    addFunction(operations, "math/rgbFromOkLCh", rgbFromOkLCh, {{Type::Float, "l"}, {Type::Float, "c"}, {Type::Float, "h"}}, {{Type::Float, "r"}, {Type::Float, "g"}, {Type::Float, "b"}});

    addJoin(operations, "math/combine2", "math/extract2", Type::Float2);
    addJoin(operations, "math/combine3", "math/extract3", Type::Float3);
    addJoin(operations, "math/combine4", "math/extract4", Type::Float4);
    addJoin(operations, "math/combine2x2", "math/extract2x2", Type::Float2x2);
    addJoin(operations, "math/combine3x3", "math/extract3x3", Type::Float3x3);
    addJoin(operations, "math/combine4x4", "math/extract4x4", Type::Float4x4);
}

void BehaviorVectors3D::addFunction(BehaviorOperations3D& operations, std::string_view name, Function function, std::initializer_list<Socket> inputs, std::initializer_list<Socket> outputs) {
    // clang-format off
    operations.addBuiltIn({}, name, [function, inputs = std::vector<Socket>(inputs), outputs = std::vector<Socket>(outputs)](BehaviorSetup3D& setup) {
        for (const Socket& input : inputs) {
            setup.addInput(input.id, input.type);
        }

        for (const Socket& output : outputs) {
            setup.addOutput(output.id, output.type);
        }

        return std::make_unique<BehaviorFunction3D>(function);
    });
    // clang-format on
}

// The numbers of a vector or a matrix are the inputs `a`, `b` and on of the operation that joins them, and the outputs `0`, `1` and on of the one that takes them apart, column by column.
void BehaviorVectors3D::addJoin(BehaviorOperations3D& operations, std::string_view joinName, std::string_view splitName, Type type) {
    // clang-format off
    operations.addBuiltIn({}, joinName, [type](BehaviorSetup3D& setup) {
        for (std::size_t index = 0; index < BehaviorValue3D::getCount(type); ++index) {
            setup.addInput(std::string(1, static_cast<char>('a' + index)), Type::Float);
        }

        setup.addOutput("value", type);
        return std::make_unique<BehaviorFunction3D>(join);
    });
    operations.addBuiltIn({}, splitName, [type](BehaviorSetup3D& setup) {
        setup.addInput("a", type);
        for (std::size_t index = 0; index < BehaviorValue3D::getCount(type); ++index) {
            setup.addOutput(std::to_string(index), Type::Float);
        }

        return std::make_unique<BehaviorFunction3D>(split);
    });
    // clang-format on
}

std::unique_ptr<BehaviorOperation3D> BehaviorVectors3D::makeLength(BehaviorSetup3D& setup) {
    setup.addInput("a", readVector(setup));
    setup.addOutput("value", Type::Float);
    return std::make_unique<BehaviorFunction3D>([](BehaviorCall3D& call) { call.setOutput(0, BehaviorValue3D::fromFloat(getLength(call.getInput(0)))); });
}

std::unique_ptr<BehaviorOperation3D> BehaviorVectors3D::makeNormalize(BehaviorSetup3D& setup) {
    const Type type = readVector(setup);
    setup.addInput("a", type);
    setup.addOutput("value", type);
    setup.addOutput("isValid", Type::Bool);
    return std::make_unique<BehaviorFunction3D>(normalize);
}

std::unique_ptr<BehaviorOperation3D> BehaviorVectors3D::makeDot(BehaviorSetup3D& setup) {
    const Type type = readVector(setup);
    setup.addInput("a", type);
    setup.addInput("b", type);
    setup.addOutput("value", Type::Float);

    // clang-format off
    return std::make_unique<BehaviorFunction3D>([](BehaviorCall3D& call) {
        const BehaviorValue3D& left = call.getInput(0);
        const BehaviorValue3D& right = call.getInput(1);
        double sum = 0.0;
        for (std::size_t index = 0; index < BehaviorValue3D::getCount(left.type); ++index) {
            sum += left.numbers[index] * right.numbers[index];
        }

        call.setOutput(0, BehaviorValue3D::fromFloat(sum));
    });
    // clang-format on
}

std::unique_ptr<BehaviorOperation3D> BehaviorVectors3D::makeTransform(BehaviorSetup3D& setup) {
    const Type type = readMatrix(setup);
    const Type vector = type == Type::Float2x2 ? Type::Float2 : type == Type::Float3x3 ? Type::Float3 : Type::Float4;
    setup.addInput("a", vector);
    setup.addInput("b", type);
    setup.addOutput("value", vector);
    return std::make_unique<BehaviorFunction3D>(transform);
}

std::unique_ptr<BehaviorOperation3D> BehaviorVectors3D::makeSlerp(BehaviorSetup3D& setup) {
    const Type type = setup.getInput("a");
    if (type != Type::Float2 && type != Type::Float3) {
        setup.fail("turns vectors of two or three numbers, and \"math/quatSlerp\" turns quaternions");
    }

    setup.addInput("a", type);
    setup.addInput("b", type);
    setup.addInput("c", Type::Float);
    setup.addOutput("value", type);
    return std::make_unique<BehaviorFunction3D>(slerp);
}

std::unique_ptr<BehaviorOperation3D> BehaviorVectors3D::makeTranspose(BehaviorSetup3D& setup) {
    const Type type = readMatrix(setup);
    setup.addInput("a", type);
    setup.addOutput("value", type);
    return std::make_unique<BehaviorFunction3D>(transpose);
}

std::unique_ptr<BehaviorOperation3D> BehaviorVectors3D::makeDeterminant(BehaviorSetup3D& setup) {
    setup.addInput("a", readMatrix(setup));
    setup.addOutput("value", Type::Float);

    // clang-format off
    return std::make_unique<BehaviorFunction3D>([](BehaviorCall3D& call) {
        const BehaviorValue3D& matrix = call.getInput(0);
        call.setOutput(0, BehaviorValue3D::fromFloat(getDeterminant(matrix.numbers, getSize(matrix.type))));
    });
    // clang-format on
}

std::unique_ptr<BehaviorOperation3D> BehaviorVectors3D::makeInverse(BehaviorSetup3D& setup) {
    const Type type = readMatrix(setup);
    setup.addInput("a", type);
    setup.addOutput("value", type);
    setup.addOutput("isValid", Type::Bool);
    return std::make_unique<BehaviorFunction3D>(invert);
}

std::unique_ptr<BehaviorOperation3D> BehaviorVectors3D::makeMultiply(BehaviorSetup3D& setup) {
    const Type type = readMatrix(setup);
    setup.addInput("a", type);
    setup.addInput("b", type);
    setup.addOutput("value", type);
    return std::make_unique<BehaviorFunction3D>(multiply);
}

std::unique_ptr<BehaviorOperation3D> BehaviorVectors3D::makeFromAngles(BehaviorSetup3D& setup) {
    static constexpr std::array<std::string_view, 6> kOrders{"xyz", "xzy", "yxz", "yzx", "zxy", "zyx"};
    std::string order = setup.readText("order").value_or("yxz");
    if (std::ranges::find(kOrders, order) == kOrders.end()) {
        order = "yxz";
    }

    setup.addInput("x", Type::Float);
    setup.addInput("y", Type::Float);
    setup.addInput("z", Type::Float);
    setup.addOutput("value", Type::Float4);
    std::array<std::size_t, 3> axes{};
    for (std::size_t index = 0; index < axes.size(); ++index) {
        axes[index] = static_cast<std::size_t>(order[index] - 'x');
    }

    return std::make_unique<AnglesOperation>(axes);
}

BehaviorValue3D::Type BehaviorVectors3D::readVector(const BehaviorSetup3D& setup) {
    const Type type = setup.getInput("a");
    if (!BehaviorValue3D::isVector(type)) {
        setup.fail(std::format("works on vectors and not on values of the type \"{}\"", core::EnumNames<Type>::name(type)));
    }

    return type;
}

// The matrix of a transformation is its second input, and the first one of every other operation.
BehaviorValue3D::Type BehaviorVectors3D::readMatrix(const BehaviorSetup3D& setup) {
    const Type first = setup.getInput("a");
    const Type type = BehaviorValue3D::isVector(first) && setup.findInput("b") ? setup.getInput("b") : first;
    if (!BehaviorValue3D::isMatrix(type)) {
        setup.fail(std::format("needs a matrix and takes a value of the type \"{}\"", core::EnumNames<Type>::name(type)));
    }

    return type;
}

void BehaviorVectors3D::normalize(BehaviorCall3D& call) {
    const BehaviorValue3D& value = call.getInput(0);
    const double length = getLength(value);
    const bool valid = std::isfinite(length) && length > 0.0;
    BehaviorValue3D result = BehaviorValue3D::getZero(value.type);
    for (std::size_t index = 0; valid && index < BehaviorValue3D::getCount(value.type); ++index) {
        result.numbers[index] = value.numbers[index] / length;
    }

    call.setOutput(0, result);
    call.setOutput(1, BehaviorValue3D::fromBool(valid));
}

void BehaviorVectors3D::rotate2D(BehaviorCall3D& call) {
    const BehaviorValue3D& value = call.getInput(0);
    const double angle = call.getInput(1).getFloat();
    const double sine = math::Math::sin(angle);
    const double cosine = math::Math::cos(angle);
    BehaviorValue3D result = BehaviorValue3D::getZero(Type::Float2);
    result.numbers[0] = value.numbers[0] * cosine - value.numbers[1] * sine;
    result.numbers[1] = value.numbers[0] * sine + value.numbers[1] * cosine;
    call.setOutput(0, result);
}

void BehaviorVectors3D::rotate3D(BehaviorCall3D& call) {
    const BehaviorValue3D& rotation = call.getInput(1);
    call.setOutput(0, makeVector(rotate(readVector(call.getInput(0)), readVector(rotation), rotation.numbers[3])));
}

void BehaviorVectors3D::transform(BehaviorCall3D& call) {
    const BehaviorValue3D& vector = call.getInput(0);
    const BehaviorValue3D& matrix = call.getInput(1);
    const std::size_t size = getSize(matrix.type);
    BehaviorValue3D result = BehaviorValue3D::getZero(vector.type);
    for (std::size_t column = 0; column < size; ++column) {
        for (std::size_t row = 0; row < size; ++row) {
            result.numbers[row] += matrix.numbers[column * size + row] * vector.numbers[column];
        }
    }

    call.setOutput(0, result);
}

// The vector turns from one direction to the other while its length goes from one length to the other, and one without a direction mixes in a line.
void BehaviorVectors3D::slerp(BehaviorCall3D& call) {
    const BehaviorValue3D& from = call.getInput(0);
    const BehaviorValue3D& to = call.getInput(1);
    const double share = call.getInput(2).getFloat();
    const double fromLength = getLength(from);
    const double toLength = getLength(to);
    if (fromLength < kThreshold || toLength < kThreshold) {
        call.setOutput(0, from.interpolate(to, share, false));
        return;
    }

    // A vector of two numbers turns in the plane around the third axis.
    const Vector start = scale(readVector(from), 1.0 / fromLength);
    const Vector end = scale(readVector(to), 1.0 / toLength);
    const double cosine = std::clamp(dot(start, end), -1.0, 1.0);
    const bool isFlat = from.type == Type::Float2;
    if (!isFlat && cosine > 1.0 - kThreshold) {
        call.setOutput(0, from.interpolate(to, share, false));
        return;
    }

    Vector axis = cross(start, end);
    if (isFlat) {
        axis = {0.0, 0.0, axis[2] < 0.0 ? -1.0 : 1.0};
    } else if (cosine < kThreshold - 1.0) {
        axis = getPerpendicular(start);
    } else {
        axis = scale(axis, 1.0 / std::sqrt(dot(axis, axis)));
    }

    const double half = 0.5 * share * math::Math::acos(cosine);
    const double length = (1.0 - share) * fromLength + share * toLength;
    BehaviorValue3D result = makeVector(scale(rotate(start, scale(axis, math::Math::sin(half)), math::Math::cos(half)), length));
    result.type = from.type;
    if (isFlat) {
        result.numbers[2] = 0.0;
    }

    call.setOutput(0, result);
}

void BehaviorVectors3D::transpose(BehaviorCall3D& call) {
    const BehaviorValue3D& matrix = call.getInput(0);
    const std::size_t size = getSize(matrix.type);
    BehaviorValue3D result = BehaviorValue3D::getZero(matrix.type);
    for (std::size_t column = 0; column < size; ++column) {
        for (std::size_t row = 0; row < size; ++row) {
            result.numbers[column * size + row] = matrix.numbers[row * size + column];
        }
    }

    call.setOutput(0, result);
}

void BehaviorVectors3D::invert(BehaviorCall3D& call) {
    const BehaviorValue3D& matrix = call.getInput(0);
    const std::size_t size = getSize(matrix.type);
    const double determinant = getDeterminant(matrix.numbers, size);
    const bool valid = std::isfinite(determinant) && determinant != 0.0;
    BehaviorValue3D result = BehaviorValue3D::getZero(matrix.type);
    for (std::size_t column = 0; valid && column < size; ++column) {
        for (std::size_t row = 0; row < size; ++row) {
            // The inverse holds the transposed cofactors over the determinant.
            const double sign = (row + column) % 2 == 0 ? 1.0 : -1.0;
            result.numbers[column * size + row] = sign * getDeterminant(getMinor(matrix.numbers, size, column, row), size - 1) / determinant;
        }
    }

    call.setOutput(0, result);
    call.setOutput(1, BehaviorValue3D::fromBool(valid));
}

void BehaviorVectors3D::multiply(BehaviorCall3D& call) {
    const BehaviorValue3D& left = call.getInput(0);
    const BehaviorValue3D& right = call.getInput(1);
    const std::size_t size = getSize(left.type);
    BehaviorValue3D result = BehaviorValue3D::getZero(left.type);
    for (std::size_t column = 0; column < size; ++column) {
        for (std::size_t inner = 0; inner < size; ++inner) {
            for (std::size_t row = 0; row < size; ++row) {
                result.numbers[column * size + row] += left.numbers[inner * size + row] * right.numbers[column * size + inner];
            }
        }
    }

    call.setOutput(0, result);
}

void BehaviorVectors3D::compose(BehaviorCall3D& call) {
    const BehaviorValue3D& translation = call.getInput(0);
    const BehaviorValue3D& rotation = call.getInput(1);
    const double x = rotation.numbers[0];
    const double y = rotation.numbers[1];
    const double z = rotation.numbers[2];
    const double w = rotation.numbers[3];
    const BehaviorValue3D& factors = call.getInput(2);
    const std::array<Vector, 3> axes{Vector{1.0 - 2.0 * (y * y + z * z), 2.0 * (x * y + z * w), 2.0 * (x * z - y * w)}, Vector{2.0 * (x * y - z * w), 1.0 - 2.0 * (x * x + z * z), 2.0 * (y * z + x * w)}, Vector{2.0 * (x * z + y * w), 2.0 * (y * z - x * w), 1.0 - 2.0 * (x * x + y * y)}};
    BehaviorValue3D result = BehaviorValue3D::getZero(Type::Float4x4);
    for (std::size_t axis = 0; axis < axes.size(); ++axis) {
        for (std::size_t row = 0; row < 3; ++row) {
            result.numbers[axis * 4 + row] = axes[axis][row] * factors.numbers[axis];
        }

        result.numbers[12 + axis] = translation.numbers[axis];
    }

    result.numbers[15] = 1.0;
    call.setOutput(0, result);
}

void BehaviorVectors3D::decompose(BehaviorCall3D& call) {
    const Numbers& matrix = call.getInput(0).numbers;
    std::array<Vector, 3> axes{};
    Vector factors{};
    bool valid = true;
    for (std::size_t axis = 0; axis < axes.size(); ++axis) {
        axes[axis] = {matrix[axis * 4], matrix[axis * 4 + 1], matrix[axis * 4 + 2]};
        factors[axis] = getLength(makeVector(axes[axis]));
        valid = valid && std::isfinite(factors[axis]) && factors[axis] > 0.0;
    }

    call.setOutput(0, makeVector({matrix[12], matrix[13], matrix[14]}));
    if (!valid) {
        call.setOutput(1, makeQuaternion({}, 1.0));
        call.setOutput(2, makeVector(factors));
        return;
    }

    for (std::size_t axis = 0; axis < axes.size(); ++axis) {
        axes[axis] = scale(axes[axis], 1.0 / factors[axis]);
    }

    // A mirrored matrix gives its mirror to the scale of the first axis.
    if (dot(cross(axes[0], axes[1]), axes[2]) < 0.0) {
        axes[0] = scale(axes[0], -1.0);
        factors[0] = -factors[0];
    }

    call.setOutput(1, getRotation(axes[0], axes[1], axes[2]));
    call.setOutput(2, makeVector(factors));
}

void BehaviorVectors3D::toAxisAngle(BehaviorCall3D& call) {
    const BehaviorValue3D& rotation = call.getInput(0);
    const double real = rotation.numbers[3];
    if (std::abs(real) > 1.0 - kThreshold) {
        call.setOutput(0, makeVector({1.0, 0.0, 0.0}));
        call.setOutput(1, BehaviorValue3D::fromFloat(0.0));
        return;
    }

    call.setOutput(0, makeVector(scale(readVector(rotation), 1.0 / std::sqrt(1.0 - real * real))));
    call.setOutput(1, BehaviorValue3D::fromFloat(2.0 * math::Math::acos(real)));
}

void BehaviorVectors3D::fromDirections(BehaviorCall3D& call) {
    const Vector from = readVector(call.getInput(0));
    const Vector to = readVector(call.getInput(1));
    const double cosine = dot(from, to);
    if (cosine > 1.0 - kThreshold) {
        call.setOutput(0, makeQuaternion({}, 1.0));
        return;
    }

    if (cosine < kThreshold - 1.0) {
        call.setOutput(0, makeQuaternion(getPerpendicular(from), 0.0));
        return;
    }

    const Vector axis = cross(from, to);
    const double factor = std::sqrt(0.5 - 0.5 * cosine) / std::sqrt(dot(axis, axis));
    call.setOutput(0, makeQuaternion(scale(axis, factor), std::sqrt(0.5 + 0.5 * cosine)));
}

void BehaviorVectors3D::fromUpForward(BehaviorCall3D& call) {
    const Vector up = readVector(call.getInput(0));
    const Vector forward = readVector(call.getInput(1));
    const Vector side = cross(up, forward);
    const double length = std::sqrt(dot(side, side));
    const Vector right = length < kThreshold ? getPerpendicular(forward) : scale(side, 1.0 / length);
    call.setOutput(0, getRotation(right, cross(forward, right), forward));
}

void BehaviorVectors3D::rgbToOkLCh(BehaviorCall3D& call) {
    const double red = call.getInput(0).getFloat();
    const double green = call.getInput(1).getFloat();
    const double blue = call.getInput(2).getFloat();
    const double l = math::Math::cbrt(0.4122214708 * red + 0.5363325363 * green + 0.0514459929 * blue);
    const double m = math::Math::cbrt(0.2119034982 * red + 0.6806995451 * green + 0.1073969566 * blue);
    const double s = math::Math::cbrt(0.0883024619 * red + 0.2817188376 * green + 0.6299787005 * blue);
    const double a = 1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s;
    const double b = 0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s;
    call.setOutput(0, BehaviorValue3D::fromFloat(0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s));
    call.setOutput(1, BehaviorValue3D::fromFloat(std::sqrt(a * a + b * b)));
    call.setOutput(2, BehaviorValue3D::fromFloat(math::Math::atan2(b, a)));
}

void BehaviorVectors3D::rgbFromOkLCh(BehaviorCall3D& call) {
    const double lightness = call.getInput(0).getFloat();
    const double chroma = call.getInput(1).getFloat();
    const double hue = call.getInput(2).getFloat();
    const double a = chroma * math::Math::cos(hue);
    const double b = chroma * math::Math::sin(hue);
    const double lRoot = lightness + 0.3963377774 * a + 0.2158037573 * b;
    const double mRoot = lightness - 0.1055613458 * a - 0.0638541728 * b;
    const double sRoot = lightness - 0.0894841775 * a - 1.2914855480 * b;
    const double l = lRoot * lRoot * lRoot;
    const double m = mRoot * mRoot * mRoot;
    const double s = sRoot * sRoot * sRoot;
    call.setOutput(0, BehaviorValue3D::fromFloat(4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s));
    call.setOutput(1, BehaviorValue3D::fromFloat(-1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s));
    call.setOutput(2, BehaviorValue3D::fromFloat(-0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s));
}

void BehaviorVectors3D::join(BehaviorCall3D& call) {
    BehaviorValue3D result = BehaviorValue3D::getZero(call.getOutput(0).type);
    for (std::size_t index = 0; index < BehaviorValue3D::getCount(result.type); ++index) {
        result.numbers[index] = call.getInput(index).getFloat();
    }

    call.setOutput(0, result);
}

void BehaviorVectors3D::split(BehaviorCall3D& call) {
    const BehaviorValue3D& value = call.getInput(0);
    for (std::size_t index = 0; index < BehaviorValue3D::getCount(value.type); ++index) {
        call.setOutput(index, BehaviorValue3D::fromFloat(value.numbers[index]));
    }
}

BehaviorValue3D BehaviorVectors3D::makeVector(const Vector& vector) noexcept {
    return {.type = Type::Float3, .numbers = {vector[0], vector[1], vector[2]}};
}

BehaviorValue3D BehaviorVectors3D::makeQuaternion(const Vector& imaginary, double real) noexcept {
    return {.type = Type::Float4, .numbers = {imaginary[0], imaginary[1], imaginary[2], real}};
}

BehaviorVectors3D::Vector BehaviorVectors3D::readVector(const BehaviorValue3D& value) noexcept {
    return {value.numbers[0], value.numbers[1], value.numbers[2]};
}

// An endless number makes an endless length even next to a `NaN`. The numbers scale by a power of 2, which rounds nothing, so the squares of very large and very small ones stay within what a double holds.
double BehaviorVectors3D::getLength(const BehaviorValue3D& value) noexcept {
    const std::size_t count = BehaviorValue3D::getCount(value.type);
    double largest = 0.0;
    for (std::size_t index = 0; index < count; ++index) {
        largest = std::max(largest, std::fabs(value.numbers[index]));
    }

    if (std::isinf(largest)) {
        return largest;
    }

    const int exponent = largest > 0.0 ? std::ilogb(largest) : 0;
    double squares = 0.0;
    for (std::size_t index = 0; index < count; ++index) {
        const double scaled = std::scalbn(value.numbers[index], -exponent);
        squares += scaled * scaled;
    }

    return std::scalbn(std::sqrt(squares), exponent);
}

double BehaviorVectors3D::dot(const Vector& left, const Vector& right) noexcept {
    return left[0] * right[0] + left[1] * right[1] + left[2] * right[2];
}

BehaviorVectors3D::Vector BehaviorVectors3D::cross(const Vector& left, const Vector& right) noexcept {
    return {left[1] * right[2] - left[2] * right[1], left[2] * right[0] - left[0] * right[2], left[0] * right[1] - left[1] * right[0]};
}

BehaviorVectors3D::Vector BehaviorVectors3D::scale(const Vector& vector, double factor) noexcept {
    return {vector[0] * factor, vector[1] * factor, vector[2] * factor};
}

BehaviorVectors3D::Vector BehaviorVectors3D::rotate(const Vector& vector, const Vector& imaginary, double real) noexcept {
    const Vector once = cross(imaginary, vector);
    const Vector twice = cross(imaginary, once);
    Vector result = vector;
    for (std::size_t axis = 0; axis < result.size(); ++axis) {
        result[axis] += 2.0 * (twice[axis] + real * once[axis]);
    }

    return result;
}

BehaviorVectors3D::Vector BehaviorVectors3D::getPerpendicular(const Vector& vector) noexcept {
    // The axis that the vector follows the least gives the cross product its largest length.
    const Vector sizes{std::abs(vector[0]), std::abs(vector[1]), std::abs(vector[2])};
    Vector axis{};
    axis[static_cast<std::size_t>(std::ranges::min_element(sizes) - sizes.begin())] = 1.0;
    const Vector side = cross(vector, axis);
    return scale(side, 1.0 / std::sqrt(dot(side, side)));
}

BehaviorValue3D BehaviorVectors3D::multiplyQuaternions(const BehaviorValue3D& left, const BehaviorValue3D& right) noexcept {
    const Vector leftPart = readVector(left);
    const Vector rightPart = readVector(right);
    const Vector side = cross(leftPart, rightPart);
    Vector imaginary{};
    for (std::size_t axis = 0; axis < imaginary.size(); ++axis) {
        imaginary[axis] = left.numbers[3] * rightPart[axis] + right.numbers[3] * leftPart[axis] + side[axis];
    }

    return makeQuaternion(imaginary, left.numbers[3] * right.numbers[3] - dot(leftPart, rightPart));
}

// The largest of the four numbers comes from the diagonal and the others from it, so no division meets a number near 0.
BehaviorValue3D BehaviorVectors3D::getRotation(const Vector& x, const Vector& y, const Vector& z) noexcept {
    const double trace = x[0] + y[1] + z[2];
    if (trace > 0.0) {
        const double size = 2.0 * std::sqrt(1.0 + trace);
        return makeQuaternion({(y[2] - z[1]) / size, (z[0] - x[2]) / size, (x[1] - y[0]) / size}, 0.25 * size);
    }

    if (x[0] >= y[1] && x[0] >= z[2]) {
        const double size = 2.0 * std::sqrt(1.0 + x[0] - y[1] - z[2]);
        return makeQuaternion({0.25 * size, (y[0] + x[1]) / size, (z[0] + x[2]) / size}, (y[2] - z[1]) / size);
    }

    if (y[1] >= z[2]) {
        const double size = 2.0 * std::sqrt(1.0 + y[1] - x[0] - z[2]);
        return makeQuaternion({(y[0] + x[1]) / size, 0.25 * size, (z[1] + y[2]) / size}, (z[0] - x[2]) / size);
    }

    const double size = 2.0 * std::sqrt(1.0 + z[2] - x[0] - y[1]);
    return makeQuaternion({(z[0] + x[2]) / size, (z[1] + y[2]) / size, 0.25 * size}, (x[1] - y[0]) / size);
}

std::size_t BehaviorVectors3D::getSize(Type type) noexcept {
    switch (type) {
    case Type::Float2x2:
        return 2;
    case Type::Float3x3:
        return 3;
    default:
        return 4;
    }
}

BehaviorVectors3D::Numbers BehaviorVectors3D::getMinor(const Numbers& matrix, std::size_t size, std::size_t row, std::size_t column) noexcept {
    Numbers result{};
    std::size_t count = 0;
    for (std::size_t from = 0; from < size; ++from) {
        for (std::size_t place = 0; from != column && place < size; ++place) {
            if (place != row) {
                result[count] = matrix[from * size + place];
                ++count;
            }
        }
    }

    return result;
}

double BehaviorVectors3D::getDeterminant(const Numbers& matrix, std::size_t size) noexcept {
    if (size == 1) {
        return matrix[0];
    }

    double determinant = 0.0;
    double sign = 1.0;
    for (std::size_t column = 0; column < size; ++column) {
        determinant += sign * matrix[column * size] * getDeterminant(getMinor(matrix, size, 0, column), size - 1);
        sign = -sign;
    }

    return determinant;
}

} // namespace haylen::nodes3d
