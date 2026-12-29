#include "haylen/core/VariantMath.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>

#include "haylen/core/Utf8.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::core {

bool VariantMath::isAnimatable(Variant::Kind kind) noexcept {
    return kind != Variant::Kind::Null && kind != Variant::Kind::Boolean && kind != Variant::Kind::Object && kind != Variant::Kind::List && kind != Variant::Kind::Map;
}

void VariantMath::requireSameKind(const Variant& first, const Variant& second) {
    const Variant::Kind kind = first.getKind();
    if (kind == Variant::Kind::List || kind == Variant::Kind::Map) {
        throw std::invalid_argument(std::format("A tween cannot travel between two values of the kind \"{}\", which has no value between two of its own. Tween the numbers, vectors, colors, rotations or texts inside it instead.", core::EnumNames<Variant::Kind>::name(kind)));
    }

    if (!isAnimatable(kind)) {
        throw std::invalid_argument(std::format("A tween animates numbers, vectors, colors, rotations and texts, not a value of the kind \"{}\".", core::EnumNames<Variant::Kind>::name(kind)));
    }

    if (first.getKind() != second.getKind()) {
        throw std::invalid_argument("A tween can only travel between two values of the same kind.");
    }
}

void VariantMath::throwNoOffset() {
    throw std::invalid_argument("A text cannot be tweened by an offset.");
}

std::string VariantMath::mixText(const std::string& from, const std::string& to, float t) {
    // A share that is NaN reveals nothing, since every comparison with it is false.
    const float share = t > 0.0F ? std::min(t, 1.0F) : 0.0F;
    const std::size_t total = Utf8::countCodePoints(to);
    const auto revealed = static_cast<std::size_t>(std::lround(share * static_cast<float>(total)));

    std::size_t toOffset = 0;
    for (std::size_t index = 0; index < revealed && toOffset < to.size(); ++index) {
        static_cast<void>(Utf8::decode(to, toOffset));
    }

    // The rest of the start text stays visible behind the revealed part, so a text can type over another one.
    std::size_t fromOffset = 0;
    for (std::size_t index = 0; index < revealed && fromOffset < from.size(); ++index) {
        static_cast<void>(Utf8::decode(from, fromOffset));
    }

    std::string result = to.substr(0, toOffset);
    result.append(from, std::min(fromOffset, from.size()));
    return result;
}

Variant VariantMath::mix(const Variant& from, const Variant& to, float t, Interpolation interpolation) {
    requireSameKind(from, to);

    switch (from.getKind()) {
    case Variant::Kind::Number:
    case Variant::Kind::Integer: {
        const double start = from.getNumber();
        double end = to.getNumber();
        if (interpolation == Interpolation::Angle) {
            end = start + static_cast<double>(math::Math::wrapAngle(static_cast<float>(end - start)));
        }

        const double value = start * (1.0 - static_cast<double>(t)) + end * static_cast<double>(t);
        if (from.getKind() == Variant::Kind::Integer) {
            return Variant::fromInteger(std::llround(value));
        }

        return Variant::fromNumber(interpolation == Interpolation::Integer ? std::round(value) : value);
    }
    case Variant::Kind::Vec2:
        return Variant::fromVec2(math::Vec2::lerp(from.getVec2(), to.getVec2(), t));
    case Variant::Kind::Vec3:
        return Variant::fromVec3(math::Vec3::lerp(from.getVec3(), to.getVec3(), t));
    case Variant::Kind::Vec4:
        return Variant::fromVec4(math::Vec4::lerp(from.getVec4(), to.getVec4(), t));
    case Variant::Kind::Dvec3:
        return Variant::fromDVec3(math::DVec3::lerp(from.getDVec3(), to.getDVec3(), static_cast<double>(t)));
    case Variant::Kind::Color:
        return Variant::fromColor(interpolation == Interpolation::Hsv ? math::Color::lerpHsv(from.getColor(), to.getColor(), t) : math::Color::lerp(from.getColor(), to.getColor(), t));
    case Variant::Kind::String:
        return Variant::fromString(mixText(from.getString(), to.getString(), t));
    case Variant::Kind::Quat:
        return Variant::fromQuat(math::Quat::slerp(from.getQuat(), to.getQuat(), t));
    case Variant::Kind::Null:
    case Variant::Kind::Boolean:
    case Variant::Kind::Object:
    case Variant::Kind::List:
    case Variant::Kind::Map:
        break;
    }

    return from;
}

Variant VariantMath::add(const Variant& value, const Variant& offset, float times) {
    requireSameKind(value, offset);

    switch (value.getKind()) {
    case Variant::Kind::Number:
        return Variant::fromNumber(value.getNumber() + offset.getNumber() * static_cast<double>(times));
    case Variant::Kind::Integer:
        return Variant::fromInteger(std::llround(value.getNumber() + offset.getNumber() * static_cast<double>(times)));
    case Variant::Kind::Vec2:
        return Variant::fromVec2(value.getVec2() + offset.getVec2() * times);
    case Variant::Kind::Vec3:
        return Variant::fromVec3(value.getVec3() + offset.getVec3() * times);
    case Variant::Kind::Vec4:
        return Variant::fromVec4(value.getVec4() + offset.getVec4() * times);
    case Variant::Kind::Dvec3:
        return Variant::fromDVec3(value.getDVec3() + offset.getDVec3() * static_cast<double>(times));
    case Variant::Kind::Color: {
        const math::Color base = value.getColor();
        const math::Color delta = offset.getColor();
        return Variant::fromColor({base.r + delta.r * times, base.g + delta.g * times, base.b + delta.b * times, base.a + delta.a * times});
    }
    case Variant::Kind::Quat: {
        // A turn by no angle has no axis, and turning by it any number of times keeps the rotation.
        const math::Quat turn = offset.getQuat();
        const float angle = turn.getAngle();
        if (angle == 0.0F) {
            return value;
        }

        return Variant::fromQuat(math::Quat::fromAxisAngle(turn.getAxis(), angle * times) * value.getQuat());
    }
    case Variant::Kind::String:
    case Variant::Kind::Null:
    case Variant::Kind::Boolean:
    case Variant::Kind::Object:
    case Variant::Kind::List:
    case Variant::Kind::Map:
        break;
    }

    throwNoOffset();
}

Variant VariantMath::difference(const Variant& end, const Variant& start) {
    requireSameKind(end, start);

    switch (end.getKind()) {
    case Variant::Kind::Number:
        return Variant::fromNumber(end.getNumber() - start.getNumber());
    case Variant::Kind::Integer:
        return Variant::fromInteger(end.getInteger() - start.getInteger());
    case Variant::Kind::Vec2:
        return Variant::fromVec2(end.getVec2() - start.getVec2());
    case Variant::Kind::Vec3:
        return Variant::fromVec3(end.getVec3() - start.getVec3());
    case Variant::Kind::Vec4:
        return Variant::fromVec4(end.getVec4() - start.getVec4());
    case Variant::Kind::Dvec3:
        return Variant::fromDVec3(end.getDVec3() - start.getDVec3());
    case Variant::Kind::Color: {
        const math::Color last = end.getColor();
        const math::Color first = start.getColor();
        return Variant::fromColor({last.r - first.r, last.g - first.g, last.b - first.b, last.a - first.a});
    }
    case Variant::Kind::Quat:
        return Variant::fromQuat(end.getQuat() * start.getQuat().getInverse());
    case Variant::Kind::String:
    case Variant::Kind::Null:
    case Variant::Kind::Boolean:
    case Variant::Kind::Object:
    case Variant::Kind::List:
    case Variant::Kind::Map:
        break;
    }

    throwNoOffset();
}

float VariantMath::distance(const Variant& from, const Variant& to, Interpolation interpolation) {
    requireSameKind(from, to);

    switch (from.getKind()) {
    case Variant::Kind::Number:
    case Variant::Kind::Integer: {
        const auto delta = static_cast<float>(to.getNumber() - from.getNumber());
        return std::fabs(interpolation == Interpolation::Angle ? math::Math::wrapAngle(delta) : delta);
    }
    case Variant::Kind::Vec2:
        return math::Vec2::distance(from.getVec2(), to.getVec2());
    case Variant::Kind::Vec3:
        return math::Vec3::distance(from.getVec3(), to.getVec3());
    case Variant::Kind::Dvec3:
        return static_cast<float>(math::DVec3::distance(from.getDVec3(), to.getDVec3()));
    case Variant::Kind::Vec4: {
        const math::Vec4 delta = to.getVec4() - from.getVec4();
        return std::sqrt(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z + delta.w * delta.w);
    }
    case Variant::Kind::Color: {
        const math::Color first = from.getColor();
        const math::Color last = to.getColor();
        return std::max({std::fabs(last.r - first.r), std::fabs(last.g - first.g), std::fabs(last.b - first.b), std::fabs(last.a - first.a)});
    }
    case Variant::Kind::String:
        return static_cast<float>(Utf8::countCodePoints(to.getString()));
    case Variant::Kind::Quat:
        return math::Quat::angleBetween(from.getQuat(), to.getQuat());
    case Variant::Kind::Null:
    case Variant::Kind::Boolean:
    case Variant::Kind::Object:
    case Variant::Kind::List:
    case Variant::Kind::Map:
        break;
    }

    return 0.0F;
}

} // namespace haylen::core
