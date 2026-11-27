#include "haylen/core/Variant.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>

namespace haylen::core {

Variant Variant::fromBool(bool value) noexcept {
    return Variant(Data(std::in_place_type<bool>, value));
}

Variant Variant::fromInteger(std::int64_t value) noexcept {
    return Variant(Data(std::in_place_type<std::int64_t>, value));
}

Variant Variant::fromNumber(double value) noexcept {
    return Variant(Data(std::in_place_type<double>, value));
}

Variant Variant::fromString(std::string value) noexcept {
    return Variant(Data(std::in_place_type<std::string>, std::move(value)));
}

Variant Variant::fromVec2(math::Vec2 value) noexcept {
    return Variant(Data(std::in_place_type<math::Vec2>, value));
}

Variant Variant::fromVec3(math::Vec3 value) noexcept {
    return Variant(Data(std::in_place_type<math::Vec3>, value));
}

Variant Variant::fromVec4(math::Vec4 value) noexcept {
    return Variant(Data(std::in_place_type<math::Vec4>, value));
}

Variant Variant::fromQuat(math::Quat value) noexcept {
    return Variant(Data(std::in_place_type<math::Quat>, value));
}

Variant Variant::fromColor(math::Color value) noexcept {
    return Variant(Data(std::in_place_type<math::Color>, value));
}

Variant Variant::fromObject(Object value) noexcept {
    return Variant(Data(std::in_place_type<Object>, value));
}

bool Variant::getBool() const {
    if (const bool* value = std::get_if<bool>(&data)) {
        return *value;
    }

    throwWrongKind(Kind::Bool);
}

// A number without a fraction reads as an integer, since scripts and files do not always tell the two apart.
std::int64_t Variant::getInteger() const {
    if (const std::int64_t* value = std::get_if<std::int64_t>(&data)) {
        return *value;
    }

    const double* number = std::get_if<double>(&data);
    if (number == nullptr || !std::isfinite(*number) || std::trunc(*number) != *number) {
        throwWrongKind(Kind::Integer);
    }

    // The bounds are the powers of two that a double holds exactly, so the comparison itself never rounds.
    constexpr double kLowest = -9223372036854775808.0;
    if (*number < kLowest || *number >= -kLowest) {
        throwWrongKind(Kind::Integer);
    }

    return static_cast<std::int64_t>(*number);
}

double Variant::getNumber() const {
    if (const double* value = std::get_if<double>(&data)) {
        return *value;
    }

    if (const std::int64_t* value = std::get_if<std::int64_t>(&data)) {
        return static_cast<double>(*value);
    }

    throwWrongKind(Kind::Number);
}

const std::string& Variant::getString() const {
    if (const std::string* value = std::get_if<std::string>(&data)) {
        return *value;
    }

    throwWrongKind(Kind::String);
}

math::Vec2 Variant::getVec2() const {
    if (const math::Vec2* value = std::get_if<math::Vec2>(&data)) {
        return *value;
    }

    throwWrongKind(Kind::Vec2);
}

math::Vec3 Variant::getVec3() const {
    if (const math::Vec3* value = std::get_if<math::Vec3>(&data)) {
        return *value;
    }

    throwWrongKind(Kind::Vec3);
}

math::Vec4 Variant::getVec4() const {
    if (const math::Vec4* value = std::get_if<math::Vec4>(&data)) {
        return *value;
    }

    throwWrongKind(Kind::Vec4);
}

math::Quat Variant::getQuat() const {
    if (const math::Quat* value = std::get_if<math::Quat>(&data)) {
        return *value;
    }

    throwWrongKind(Kind::Quat);
}

math::Color Variant::getColor() const {
    if (const math::Color* value = std::get_if<math::Color>(&data)) {
        return *value;
    }

    throwWrongKind(Kind::Color);
}

Variant::Object Variant::getObject() const {
    if (const Object* value = std::get_if<Object>(&data)) {
        return *value;
    }

    throwWrongKind(Kind::Object);
}

std::string_view Variant::kindName(Kind value) noexcept {
    const auto found = std::ranges::find(kKindNames, value, &std::pair<std::string_view, Kind>::second);
    return found != kKindNames.end() ? found->first : std::string_view{};
}

std::optional<Variant::Kind> Variant::kindFromName(std::string_view name) noexcept {
    const auto found = std::ranges::find(kKindNames, name, &std::pair<std::string_view, Kind>::first);
    return found != kKindNames.end() ? std::optional(found->second) : std::nullopt;
}

void Variant::throwWrongKind(Kind expected) const {
    throw std::invalid_argument(std::format("Expected a value of the kind \"{}\", but got one of the kind \"{}\".", kindName(expected), kindName(getKind())));
}

void Variant::throwOutOfRange(std::int64_t value) {
    throw std::invalid_argument(std::format("The integer {} is out of the range that this value takes.", value));
}

void Variant::throwOutOfRange(std::uint64_t value) {
    throw std::invalid_argument(std::format("The integer {} is larger than the largest integer that a value holds.", value));
}

void Variant::requireObjectType(const Object& object, const std::type_info& expected) {
    if (object.type == nullptr || *object.type != expected) {
        throw std::invalid_argument("The object is not of the type that this value takes.");
    }
}

} // namespace haylen::core
