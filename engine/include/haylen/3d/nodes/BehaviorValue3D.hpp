#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>

#include "haylen/3d/nodes/BehaviorReference3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::nodes3d {

// A value of a behavior graph with its type, which copies without allocating. Every number is a double, which also holds the whole numbers of `int` and the 0 or 1 of `bool` without a loss, and a matrix keeps its columns one after another.
struct BehaviorValue3D {
    // The type of a value, named after its signature in `KHR_interactivity`. A custom type belongs to an extension that defines it and holds nothing that the graph reads.
    enum class Type : std::uint8_t {
        Bool,
        Float,
        Float2,
        Float3,
        Float4,
        Float2x2,
        Float3x3,
        Float4x4,
        Int,
        Ref,
        Custom,
    };

    Type type = Type::Float;
    std::array<double, 16> numbers{};
    BehaviorReference3D reference{};

    // The default value of a type: `NaN` in every number of the `float` types, 0, `false` or no reference.
    [[nodiscard]] static BehaviorValue3D getDefault(Type type) noexcept;

    // A value of the type whose numbers are all 0.
    [[nodiscard]] static BehaviorValue3D getZero(Type type) noexcept {
        return {.type = type};
    }

    [[nodiscard]] static BehaviorValue3D fromBool(bool value) noexcept {
        return {.type = Type::Bool, .numbers = {value ? 1.0 : 0.0}};
    }

    [[nodiscard]] static BehaviorValue3D fromInt(std::int32_t value) noexcept {
        return {.type = Type::Int, .numbers = {static_cast<double>(value)}};
    }

    [[nodiscard]] static BehaviorValue3D fromFloat(double value) noexcept {
        return {.type = Type::Float, .numbers = {value}};
    }

    [[nodiscard]] static BehaviorValue3D fromReference(BehaviorReference3D value) noexcept {
        return {.type = Type::Ref, .reference = value};
    }

    [[nodiscard]] static BehaviorValue3D fromVec2(math::Vec2 value) noexcept {
        return {.type = Type::Float2, .numbers = {value.x, value.y}};
    }

    [[nodiscard]] static BehaviorValue3D fromVec3(math::Vec3 value) noexcept {
        return {.type = Type::Float3, .numbers = {value.x, value.y, value.z}};
    }

    [[nodiscard]] static BehaviorValue3D fromVec4(math::Vec4 value) noexcept {
        return {.type = Type::Float4, .numbers = {value.x, value.y, value.z, value.w}};
    }

    [[nodiscard]] static BehaviorValue3D fromQuat(math::Quat value) noexcept {
        return {.type = Type::Float4, .numbers = {value.x, value.y, value.z, value.w}};
    }

    [[nodiscard]] static BehaviorValue3D fromMat4(const math::Mat4& value) noexcept;

    // The count of the numbers that a value of the type holds, which is 0 for a reference and a custom type.
    [[nodiscard]] static std::size_t getCount(Type type) noexcept;

    // Whether the type is `float`, a vector or a matrix.
    [[nodiscard]] static bool isFloat(Type type) noexcept {
        return type >= Type::Float && type <= Type::Float4x4;
    }

    // Whether the type is `float` or a vector.
    [[nodiscard]] static bool isVector(Type type) noexcept {
        return type >= Type::Float && type <= Type::Float4;
    }

    [[nodiscard]] static bool isMatrix(Type type) noexcept {
        return type >= Type::Float2x2 && type <= Type::Float4x4;
    }

    [[nodiscard]] bool getBool() const noexcept {
        return numbers[0] != 0.0;
    }

    [[nodiscard]] std::int32_t getInt() const noexcept {
        return static_cast<std::int32_t>(numbers[0]);
    }

    [[nodiscard]] double getFloat() const noexcept {
        return numbers[0];
    }

    // The first numbers of the value in the precision of the scene.
    [[nodiscard]] math::Vec2 getVec2() const noexcept;
    [[nodiscard]] math::Vec3 getVec3() const noexcept;
    [[nodiscard]] math::Vec4 getVec4() const noexcept;
    [[nodiscard]] math::Quat getQuat() const noexcept;

    // The value between this one and `target` at the share `share` of the way, along the shorter arc of two quaternions with `slerp`.
    [[nodiscard]] BehaviorValue3D interpolate(const BehaviorValue3D& target, double share, bool slerp) const noexcept;

    // The value for a caller that does not know the graph: a boolean, a number, a vector, the numbers of a matrix as a list, or a reference as its text, which is null for no reference and for a custom type.
    [[nodiscard]] core::Variant toVariant() const;

    // The value as people read it, such as `3.5`, `true`, `(1, 2, 3)` or `/nodes/3`.
    [[nodiscard]] std::string toText() const;

    friend bool operator==(const BehaviorValue3D& left, const BehaviorValue3D& right) noexcept = default;
};

} // namespace haylen::nodes3d

namespace haylen::core {

template <> struct EnumNames<haylen::nodes3d::BehaviorValue3D::Type> : EnumTable<haylen::nodes3d::BehaviorValue3D::Type> {
    static constexpr std::array<Entry, 11> kNames{{{"bool", Value::Bool}, {"float", Value::Float}, {"float2", Value::Float2}, {"float3", Value::Float3}, {"float4", Value::Float4}, {"float2x2", Value::Float2x2}, {"float3x3", Value::Float3x3}, {"float4x4", Value::Float4x4}, {"int", Value::Int}, {"ref", Value::Ref}, {"custom", Value::Custom}}};
};

} // namespace haylen::core
