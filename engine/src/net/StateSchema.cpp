#include "haylen/net/StateSchema.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <format>
#include <limits>
#include <stdexcept>
#include <utility>

#include "haylen/core/Fnv1a.hpp"
#include "net/StateField.hpp"

namespace haylen::net {

void StateSchema::refuse(const Type& type, const Field& field, std::string_view reason) {
    throw std::invalid_argument(std::format("The field \"{}\" of the type \"{}\" {}", field.name, type.name, reason));
}

void StateSchema::checkField(const Type& type, const Field& field) {
    const bool components = field.kind == FieldKind::Number || field.kind == FieldKind::Vec2 || field.kind == FieldKind::Vec3 || field.kind == FieldKind::Color;
    const bool ranged = components || field.kind == FieldKind::Integer;
    if (!ranged && (field.min || field.max)) {
        refuse(type, field, "takes no \"min\" and no \"max\", which only integers, numbers, vectors and colors have.");
    }

    if (field.kind != FieldKind::Integer && field.kind != FieldKind::Color && field.min.has_value() != field.max.has_value()) {
        refuse(type, field, "needs both \"min\" and \"max\", or none of them.");
    }

    if (field.precision && !components && field.kind != FieldKind::Quat) {
        refuse(type, field, "takes no \"precision\", which only numbers, vectors, rotations and colors have.");
    }

    // The range and the precision stay within the floats that the vectors hold.
    constexpr double limit = std::numeric_limits<float>::max();
    const double steps = std::numeric_limits<std::uint32_t>::max();
    if (field.precision && !(*field.precision > 0.0 && *field.precision * steps <= limit)) {
        refuse(type, field, "needs a \"precision\" above 0 that is finite.");
    }

    if (field.kind == FieldKind::Quat && field.precision && (*field.precision > 1.0 || *field.precision < 1e-6)) {
        refuse(type, field, "needs a \"precision\" from 0.000001 to 1 radian.");
    }

    // An integer and a color travel as a range of steps also without a range of their own.
    const bool whole = field.kind == FieldKind::Integer;
    if (field.min || field.max || whole || field.kind == FieldKind::Color) {
        const double min = field.min.value_or(whole ? std::numeric_limits<std::int32_t>::min() : 0.0);
        const double max = field.max.value_or(whole ? std::numeric_limits<std::int32_t>::max() : 1.0);
        if (!(min >= -limit && max <= limit && min < max)) {
            refuse(type, field, "needs a finite \"min\" below its \"max\".");
        }

        if (whole && (min != std::floor(min) || max != std::floor(max))) {
            refuse(type, field, "needs a \"min\" and a \"max\" without a fraction, since it holds integers.");
        }

        if ((max - min) / (whole ? 1.0 : field.precision.value_or((max - min) / 255.0)) > (whole ? steps : steps - 1.0)) {
            refuse(type, field, "has more values than 32 bits hold. Give it a smaller range or a larger \"precision\".");
        }
    }

    if (field.kind == FieldKind::String && (field.maxSize == 0 || field.maxSize > kMaxTextSize)) {
        refuse(type, field, std::format("needs a \"maxSize\" from 1 to {} bytes.", kMaxTextSize));
    }

    if (field.interpolate && !components && field.kind != FieldKind::Quat) {
        refuse(type, field, "cannot interpolate, which only numbers, vectors, rotations and colors do.");
    }

    if (!(field.snapDistance >= 0.0 && field.snapDistance <= limit) || (field.snapDistance > 0.0 && !field.interpolate)) {
        refuse(type, field, "takes a \"snapDistance\" of 0 or more that is finite, and only when it interpolates.");
    }

    // The initial value goes through the words of the field, which refuse a value of another kind or out of the range.
    const StateField words(field, type.name);
    std::vector<std::uint32_t> initial(words.getWordCount());
    words.quantizeInitial(initial);
}

std::size_t StateSchema::add(Type type) {
    if (type.name.empty() || findType(type.name)) {
        throw std::invalid_argument(std::format("A type of the state needs a name that no other type has, and \"{}\" is not.", type.name));
    }

    if (types.size() == kMaxTypes) {
        throw std::invalid_argument(std::format("The state takes up to {} types.", kMaxTypes));
    }

    if (type.fields.empty() || type.fields.size() > kMaxFields) {
        throw std::invalid_argument(std::format("The type \"{}\" needs from 1 to {} fields, and {} is not.", type.name, kMaxFields, type.fields.size()));
    }

    for (std::size_t index = 0; index < type.fields.size(); ++index) {
        const Field& field = type.fields[index];
        if (field.name.empty() || findField(type, field.name) != index) {
            throw std::invalid_argument(std::format("A field of the type \"{}\" needs a name that no other field has, and \"{}\" is not.", type.name, field.name));
        }

        checkField(type, field);
    }

    if (!type.position.empty()) {
        const std::optional<std::size_t> place = findField(type, type.position);
        if (!place || (type.fields[*place].kind != FieldKind::Vec2 && type.fields[*place].kind != FieldKind::Vec3)) {
            throw std::invalid_argument(std::format("The position of the type \"{}\" names one of its fields that holds a vector, and \"{}\" is not.", type.name, type.position));
        }
    }

    if (!std::isfinite(type.priority) || type.priority <= 0.0) {
        throw std::invalid_argument(std::format("The priority of the type \"{}\" is finite and above 0.", type.name));
    }

    if (!std::isfinite(type.radius) || type.radius < 0.0 || (type.radius > 0.0 && type.position.empty())) {
        throw std::invalid_argument(std::format("The radius of the type \"{}\" is finite and 0 or more, and needs the \"position\" that it measures from.", type.name));
    }

    types.push_back(std::move(type));
    return types.size() - 1;
}

std::optional<std::size_t> StateSchema::findType(std::string_view name) const noexcept {
    const auto found = std::ranges::find(types, name, &Type::name);
    return found == types.end() ? std::nullopt : std::optional<std::size_t>(static_cast<std::size_t>(found - types.begin()));
}

std::optional<std::size_t> StateSchema::findField(const Type& type, std::string_view name) noexcept {
    const auto found = std::ranges::find(type.fields, name, &Field::name);
    return found == type.fields.end() ? std::nullopt : std::optional<std::size_t>(static_cast<std::size_t>(found - type.fields.begin()));
}

std::uint32_t StateSchema::getHash() const {
    core::Fnv1a<std::uint32_t> hash;
    // clang-format off
    const auto mixNumber = [&hash](const std::optional<double>& number) {
        const auto bits = std::bit_cast<std::uint64_t>(number.value_or(-0.0));
        hash.mix(static_cast<std::uint32_t>(bits));
        hash.mix(static_cast<std::uint32_t>(bits >> 32U));
    };
    // clang-format on

    for (const Type& type : types) {
        hash.mix(type.name);
        hash.mix(static_cast<std::uint32_t>(type.fields.size()));
        for (const Field& field : type.fields) {
            hash.mix(field.name);
            hash.mix(static_cast<std::uint32_t>(field.kind));
            hash.mix(static_cast<std::uint32_t>(field.audience));
            hash.mix(static_cast<std::uint32_t>(field.writer));
            hash.mix(static_cast<std::uint32_t>(field.interpolate ? 1 : 0));
            hash.mix(static_cast<std::uint32_t>(field.maxSize));
            mixNumber(field.min);
            mixNumber(field.max);
            mixNumber(field.precision);

            // An object without a baseline travels as its difference to the initial values, so those decide the packets too.
            const StateField words(field, type.name);
            std::vector<std::uint32_t> initial(words.getWordCount());
            words.quantizeInitial(initial);
            std::ranges::for_each(initial, [&hash](std::uint32_t word) { hash.mix(word); });
        }
    }

    return hash.getValue();
}

} // namespace haylen::net
