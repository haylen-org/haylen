#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/3d/nodes/BehaviorCall3D.hpp"
#include "haylen/3d/nodes/BehaviorOperation3D.hpp"
#include "haylen/3d/nodes/BehaviorOperations3D.hpp"
#include "haylen/3d/nodes/BehaviorSetup3D.hpp"
#include "haylen/3d/nodes/BehaviorValue3D.hpp"

namespace haylen::nodes3d {

// The operations of `KHR_interactivity` that work on numbers one by one: the constants, the arithmetic of real and whole numbers, the comparisons, the trigonometry, the exponents, the bits, the logic, the choice between values and the conversions between types.
class BehaviorMath3D final {
  public:
    static void addTo(BehaviorOperations3D& operations);

    // The arithmetic that other families share.
    [[nodiscard]] static double min(double left, double right) noexcept;
    [[nodiscard]] static double max(double left, double right) noexcept;

  private:
    // The types that an operation on real numbers takes: a number alone, a vector or a number, or a matrix too.
    enum class Domain : std::uint8_t {
        Number,
        Vector,
        Matrix,
    };

    using RealFunction = double (*)(const std::array<double, 3>& inputs) noexcept;
    using WholeFunction = std::int32_t (*)(const std::array<std::int32_t, 3>& inputs) noexcept;
    using RealTest = bool (*)(double left, double right) noexcept;
    using WholeTest = bool (*)(std::int32_t left, std::int32_t right) noexcept;

    // An operation that makes each number of its output from the numbers at the same place of its one to three inputs, for real numbers, for whole numbers or for both.
    struct Numeric {
        std::string_view name;
        std::size_t inputs = 1;
        Domain domain = Domain::Matrix;
        RealFunction real = nullptr;
        WholeFunction whole = nullptr;
    };

    struct Comparison {
        std::string_view name;
        RealTest real = nullptr;
        WholeTest whole = nullptr;
    };

    struct Conversion {
        std::string_view name;
        BehaviorValue3D::Type from = BehaviorValue3D::Type::Bool;
        BehaviorValue3D::Type to = BehaviorValue3D::Type::Bool;
    };

    class NumericOperation;
    class ComparisonOperation;
    class SwitchOperation;

    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeNumeric(BehaviorSetup3D& setup, const Numeric& numeric);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeComparison(BehaviorSetup3D& setup, const Comparison& comparison);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeEquality(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeReferenceEquality(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeSelect(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeSwitch(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeRandom(BehaviorSetup3D& setup);
    [[nodiscard]] static bool takes(Domain domain, BehaviorValue3D::Type type) noexcept;

    static void compareNumbers(BehaviorCall3D& call);
    static void convert(BehaviorCall3D& call);
    [[nodiscard]] static double power(double base, double exponent) noexcept;
    [[nodiscard]] static std::int32_t wrap(std::int64_t value) noexcept;
    [[nodiscard]] static std::int32_t toWhole(double value) noexcept;

    // The operations of each kind with their names in the extension.
    [[nodiscard]] static const std::vector<Numeric>& getNumerics();
    [[nodiscard]] static const std::vector<Comparison>& getComparisons();
};

} // namespace haylen::nodes3d
