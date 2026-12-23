#pragma once

#include <array>
#include <cstddef>
#include <initializer_list>
#include <memory>
#include <string_view>

#include "haylen/3d/nodes/BehaviorCall3D.hpp"
#include "haylen/3d/nodes/BehaviorOperation3D.hpp"
#include "haylen/3d/nodes/BehaviorOperations3D.hpp"
#include "haylen/3d/nodes/BehaviorSetup3D.hpp"
#include "haylen/3d/nodes/BehaviorValue3D.hpp"

namespace haylen::nodes3d {

// The operations of `KHR_interactivity` that work on vectors, matrices, quaternions and colors as a whole, and those that join numbers into them and take them apart.
class BehaviorVectors3D final {
  public:
    static void addTo(BehaviorOperations3D& operations);

  private:
    using Type = BehaviorValue3D::Type;
    using Numbers = std::array<double, 16>;
    using Vector = std::array<double, 3>;
    using Function = void (*)(BehaviorCall3D& call);

    struct Socket {
        Type type = Type::Float;
        std::string_view id;
    };

    class AnglesOperation;

    // Two directions or quaternions whose cosine lies this close to 1 or -1 count as parallel, and a length below it as 0.
    static constexpr double kThreshold = 1e-8;

    static void addFunction(BehaviorOperations3D& operations, std::string_view name, Function function, std::initializer_list<Socket> inputs, std::initializer_list<Socket> outputs);
    static void addJoin(BehaviorOperations3D& operations, std::string_view joinName, std::string_view splitName, Type type);

    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeLength(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeNormalize(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeDot(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeTransform(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeSlerp(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeTranspose(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeDeterminant(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeInverse(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeMultiply(BehaviorSetup3D& setup);
    [[nodiscard]] static std::unique_ptr<BehaviorOperation3D> makeFromAngles(BehaviorSetup3D& setup);
    [[nodiscard]] static Type readVector(const BehaviorSetup3D& setup);
    [[nodiscard]] static Type readMatrix(const BehaviorSetup3D& setup);

    static void normalize(BehaviorCall3D& call);
    static void rotate2D(BehaviorCall3D& call);
    static void rotate3D(BehaviorCall3D& call);
    static void transform(BehaviorCall3D& call);
    static void slerp(BehaviorCall3D& call);
    static void transpose(BehaviorCall3D& call);
    static void invert(BehaviorCall3D& call);
    static void multiply(BehaviorCall3D& call);
    static void compose(BehaviorCall3D& call);
    static void decompose(BehaviorCall3D& call);
    static void toAxisAngle(BehaviorCall3D& call);
    static void fromDirections(BehaviorCall3D& call);
    static void fromUpForward(BehaviorCall3D& call);
    static void rgbToOkLCh(BehaviorCall3D& call);
    static void rgbFromOkLCh(BehaviorCall3D& call);
    static void join(BehaviorCall3D& call);
    static void split(BehaviorCall3D& call);

    [[nodiscard]] static BehaviorValue3D makeVector(const Vector& vector) noexcept;
    [[nodiscard]] static BehaviorValue3D makeQuaternion(const Vector& imaginary, double real) noexcept;
    [[nodiscard]] static Vector readVector(const BehaviorValue3D& value) noexcept;
    [[nodiscard]] static double getLength(const BehaviorValue3D& value) noexcept;
    [[nodiscard]] static double dot(const Vector& left, const Vector& right) noexcept;
    [[nodiscard]] static Vector cross(const Vector& left, const Vector& right) noexcept;
    [[nodiscard]] static Vector scale(const Vector& vector, double factor) noexcept;
    [[nodiscard]] static Vector rotate(const Vector& vector, const Vector& imaginary, double real) noexcept;

    // A unit vector at a right angle to a vector that is not 0.
    [[nodiscard]] static Vector getPerpendicular(const Vector& vector) noexcept;

    // The product of two quaternions, which turns by `right` first.
    [[nodiscard]] static BehaviorValue3D multiplyQuaternions(const BehaviorValue3D& left, const BehaviorValue3D& right) noexcept;

    // The unit quaternion of the rotation whose axes are the three columns.
    [[nodiscard]] static BehaviorValue3D getRotation(const Vector& x, const Vector& y, const Vector& z) noexcept;

    // The count of the columns of a square matrix.
    [[nodiscard]] static std::size_t getSize(Type type) noexcept;

    // The matrix without one row and one column.
    [[nodiscard]] static Numbers getMinor(const Numbers& matrix, std::size_t size, std::size_t row, std::size_t column) noexcept;
    [[nodiscard]] static double getDeterminant(const Numbers& matrix, std::size_t size) noexcept;
};

} // namespace haylen::nodes3d
