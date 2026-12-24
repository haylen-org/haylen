#include "haylen/3d/nodes/BehaviorValue3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <iterator>
#include <limits>
#include <vector>

namespace haylen::nodes3d {

BehaviorValue3D BehaviorValue3D::getDefault(Type type) noexcept {
    BehaviorValue3D value{.type = type};
    if (isFloat(type)) {
        std::fill_n(value.numbers.begin(), getCount(type), std::numeric_limits<double>::quiet_NaN());
    }

    return value;
}

BehaviorValue3D BehaviorValue3D::fromMat4(const math::Mat4& value) noexcept {
    BehaviorValue3D result{.type = Type::Float4x4};
    std::ranges::copy(value.values, result.numbers.begin());
    return result;
}

std::size_t BehaviorValue3D::getCount(Type type) noexcept {
    switch (type) {
    case Type::Bool:
    case Type::Int:
    case Type::Float:
        return 1;
    case Type::Float2:
        return 2;
    case Type::Float3:
        return 3;
    case Type::Float4:
    case Type::Float2x2:
        return 4;
    case Type::Float3x3:
        return 9;
    case Type::Float4x4:
        return 16;
    case Type::Ref:
    case Type::Custom:
        break;
    }

    return 0;
}

core::Variant BehaviorValue3D::toVariant() const {
    switch (type) {
    case Type::Bool:
        return core::Variant::fromBool(getBool());
    case Type::Int:
        return core::Variant::fromInteger(getInt());
    case Type::Float:
        return core::Variant::fromNumber(getFloat());
    case Type::Float2:
        return core::Variant::fromVec2(getVec2());
    case Type::Float3:
        return core::Variant::fromVec3(getVec3());
    case Type::Float4:
        return core::Variant::fromVec4(getVec4());
    case Type::Float2x2:
    case Type::Float3x3:
    case Type::Float4x4:
        return core::Variant::of(std::vector<double>(numbers.begin(), numbers.begin() + static_cast<std::ptrdiff_t>(getCount(type))));
    case Type::Ref:
        return reference.isNull() ? core::Variant() : core::Variant::fromString(reference.toText());
    case Type::Custom:
        break;
    }

    return {};
}

math::Vec2 BehaviorValue3D::getVec2() const noexcept {
    return {static_cast<float>(numbers[0]), static_cast<float>(numbers[1])};
}

math::Vec3 BehaviorValue3D::getVec3() const noexcept {
    return {static_cast<float>(numbers[0]), static_cast<float>(numbers[1]), static_cast<float>(numbers[2])};
}

math::Vec4 BehaviorValue3D::getVec4() const noexcept {
    return {static_cast<float>(numbers[0]), static_cast<float>(numbers[1]), static_cast<float>(numbers[2]), static_cast<float>(numbers[3])};
}

math::Quat BehaviorValue3D::getQuat() const noexcept {
    return {static_cast<float>(numbers[0]), static_cast<float>(numbers[1]), static_cast<float>(numbers[2]), static_cast<float>(numbers[3])};
}

BehaviorValue3D BehaviorValue3D::interpolate(const BehaviorValue3D& target, double share, bool slerp) const noexcept {
    // Two quaternions this close to each other mix in a line, since the sine of the angle between them loses its precision.
    constexpr double kStraight = 0.9995;

    double from = 1.0 - share;
    double to = share;
    if (slerp) {
        double cosine = 0.0;
        for (std::size_t index = 0; index < 4; ++index) {
            cosine += numbers[index] * target.numbers[index];
        }

        const double turn = cosine < 0.0 ? -1.0 : 1.0;
        cosine = std::abs(cosine);
        if (cosine < kStraight) {
            const double angle = math::Math::acos(cosine);
            from = math::Math::sin(angle * (1.0 - share)) / math::Math::sin(angle);
            to = math::Math::sin(angle * share) / math::Math::sin(angle);
        }

        to *= turn;
    }

    BehaviorValue3D result{.type = type};
    for (std::size_t index = 0; index < getCount(type); ++index) {
        result.numbers[index] = numbers[index] * from + target.numbers[index] * to;
    }

    return result;
}

std::string BehaviorValue3D::toText() const {
    switch (type) {
    case Type::Bool:
        return getBool() ? "true" : "false";
    case Type::Int:
        return std::format("{}", getInt());
    case Type::Float:
        return std::format("{}", numbers[0]);
    case Type::Ref:
        return reference.toText();
    case Type::Custom:
        return "custom";
    default:
        break;
    }

    std::string text = "(";
    for (std::size_t index = 0; index < getCount(type); ++index) {
        std::format_to(std::back_inserter(text), "{}{}", index == 0 ? "" : ", ", numbers[index]);
    }

    text += ')';
    return text;
}

} // namespace haylen::nodes3d
