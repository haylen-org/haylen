#include "haylen/nodes/PropertyJson.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/core/JsonNumber.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::nodes {

core::Variant PropertyJson::read(std::string_view owner, const core::TypeDescriptor::Property& property, const core::Json& value) {
    if (value.is_null() && property.isNullable()) {
        return {};
    }

    return readKind({.owner = owner, .property = property}, property.getKind(), value);
}

// Only a value of another kind than the property, such as the name of a value of an enum or a list of numbers for a vector, takes the way through JSON, which knows every form that a property takes.
core::Variant PropertyJson::accept(std::string_view owner, const core::TypeDescriptor::Property& property, const core::Variant& value) {
    using Kind = core::Variant::Kind;
    const Kind kind = value.getKind();
    if (kind != property.getKind()) {
        return read(owner, property, write(property, value));
    }

    switch (kind) {
    case Kind::Bool:
        return value;
    case Kind::Vec2: {
        const math::Vec2 vector = value.getVec2();
        requireNumbers(property, {vector.x, vector.y});
        return value;
    }
    case Kind::Vec3: {
        const math::Vec3 vector = value.getVec3();
        requireNumbers(property, {vector.x, vector.y, vector.z});
        return value;
    }
    case Kind::Vec4: {
        const math::Vec4 vector = value.getVec4();
        requireNumbers(property, {vector.x, vector.y, vector.z, vector.w});
        return value;
    }
    case Kind::Quat: {
        const math::Quat rotation = value.getQuat();
        requireNumbers(property, {rotation.x, rotation.y, rotation.z, rotation.w});
        return value;
    }
    case Kind::Color: {
        const math::Color color = value.getColor();
        requireNumbers(property, {color.r, color.g, color.b, color.a});
        return value;
    }
    default:
        return read(owner, property, write(property, value));
    }
}

void PropertyJson::requireNumbers(const core::TypeDescriptor::Property& property, std::initializer_list<float> numbers) {
    if (std::ranges::any_of(numbers, [](float number) { return std::isnan(number); })) {
        refuseNotANumber(property);
    }
}

core::Variant PropertyJson::readKind(const Subject& subject, core::Variant::Kind kind, const core::Json& value) {
    using Kind = core::Variant::Kind;
    const core::TypeDescriptor::Property& property = subject.property;
    switch (kind) {
    case Kind::Bool:
        if (value.is_boolean()) {
            return core::Variant::fromBool(value.get<bool>());
        }
        break;
    case Kind::Integer:
        if (property.isEnum() && value.is_string()) {
            const std::optional<std::int64_t> found = property.findEnumValue(value.get<std::string>());
            if (found.has_value()) {
                return core::Variant::fromInteger(*found);
            }
        }

        if (!property.isEnum() && value.is_number_integer()) {
            return core::Variant::fromInteger(value.get<std::int64_t>());
        }
        break;
    case Kind::Number:
        if (const std::optional<double> number = readNumber(subject, value)) {
            return core::Variant::fromNumber(*number);
        }
        break;
    case Kind::String:
        if (value.is_string() && property.isChoice(value.get_ref<const std::string&>())) {
            return core::Variant::fromString(value.get<std::string>());
        }
        break;
    case Kind::Vec2:
        if (value.is_array() && value.size() == 2) {
            return core::Variant::fromVec2({number(subject, value, 0), number(subject, value, 1)});
        }
        break;
    case Kind::Vec3:
        if (value.is_array() && value.size() == 3) {
            return core::Variant::fromVec3({number(subject, value, 0), number(subject, value, 1), number(subject, value, 2)});
        }
        break;
    case Kind::Vec4:
        if (value.is_array() && value.size() == 4) {
            return core::Variant::fromVec4({number(subject, value, 0), number(subject, value, 1), number(subject, value, 2), number(subject, value, 3)});
        }
        break;
    case Kind::Dvec3:
        if (value.is_array() && value.size() == 3) {
            return core::Variant::fromDVec3({wideNumber(subject, value, 0), wideNumber(subject, value, 1), wideNumber(subject, value, 2)});
        }
        break;
    case Kind::Quat:
        if (value.is_array() && value.size() == 4) {
            return core::Variant::fromQuat({number(subject, value, 0), number(subject, value, 1), number(subject, value, 2), number(subject, value, 3)});
        }
        break;
    case Kind::Color:
        if (value.is_string()) {
            const std::optional<math::Color> color = math::Color::parse(value.get<std::string>());
            if (color.has_value()) {
                return core::Variant::fromColor(*color);
            }
        }

        if (value.is_array() && value.size() == 4) {
            return core::Variant::fromColor({number(subject, value, 0), number(subject, value, 1), number(subject, value, 2), number(subject, value, 3)});
        }
        break;
    case Kind::List:
        if (value.is_array() && property.getItemKind().has_value()) {
            std::vector<core::Variant> items;
            items.reserve(value.size());
            for (const core::Json& item : value) {
                items.push_back(readKind(subject, *property.getItemKind(), item));
            }

            return core::Variant::fromList(std::move(items));
        }
        break;
    case Kind::Null:
    case Kind::Object:
    case Kind::Map:
        break;
    }

    refuse(subject, kind);
}

float PropertyJson::number(const Subject& subject, const core::Json& value, std::size_t index) {
    const std::optional<double> number = readNumber(subject, value[index]);
    if (!number) {
        refuse(subject, "an array of numbers");
    }

    return static_cast<float>(*number);
}

// A place in 64 bits is finite, and it keeps every digit that the file holds.
double PropertyJson::wideNumber(const Subject& subject, const core::Json& value, std::size_t index) {
    const double number = value[index].is_number() ? value[index].get<double>() : std::numeric_limits<double>::infinity();
    if (!std::isfinite(number)) {
        refuse(subject, "an array of finite numbers");
    }

    return number;
}

// A property that takes a value without end, such as the far plane of a camera, holds the infinity that a script or a file gives it, while a finite number past the range of floats has no float to become.
std::optional<double> PropertyJson::readNumber(const Subject& subject, const core::Json& value) {
    const auto* text = value.get_ptr<const std::string*>();
    if (text != nullptr && (*text == kInfinity || *text == kNegativeInfinity)) {
        return *text == kInfinity ? std::numeric_limits<double>::infinity() : -std::numeric_limits<double>::infinity();
    }

    if (!value.is_number()) {
        return std::nullopt;
    }

    const auto number = value.get<double>();
    if (!std::isfinite(number)) {
        return number;
    }

    try {
        static_cast<void>(core::JsonNumber::toFloat(value));
    } catch (const std::invalid_argument& error) {
        throw std::invalid_argument("The property \"" + subject.property.getName() + "\" of the \"" + std::string(subject.owner) + "\" component does not fit. " + error.what());
    }

    // The shortest form of the largest float lies a little above it.
    constexpr double kLargest = std::numeric_limits<float>::max();
    return std::clamp(number, -kLargest, kLargest);
}

void PropertyJson::refuse(const Subject& subject, std::string_view expected) {
    throw std::invalid_argument("The property \"" + subject.property.getName() + "\" of the \"" + std::string(subject.owner) + "\" component takes " + std::string(expected) + ".");
}

void PropertyJson::refuse(const Subject& subject, core::Variant::Kind kind) {
    using Kind = core::Variant::Kind;
    std::string expected = "a value it can hold";
    switch (kind) {
    case Kind::Bool:
        expected = "true or false";
        break;
    case Kind::Integer:
        expected = subject.property.isEnum() ? "the name of one of its values" : "a whole number";
        break;
    case Kind::Number:
        expected = "a number";
        break;
    case Kind::String:
        expected = subject.property.getChoices().empty() ? "a text" : "one of its options";
        break;
    case Kind::Vec2:
        expected = "an array of 2 numbers";
        break;
    case Kind::Vec3:
    case Kind::Dvec3:
        expected = "an array of 3 numbers";
        break;
    case Kind::Vec4:
    case Kind::Quat:
        expected = "an array of 4 numbers";
        break;
    case Kind::Color:
        expected = "a color such as \"#FFFFFFFF\"";
        break;
    case Kind::List:
        expected = "an array";
        break;
    case Kind::Null:
    case Kind::Object:
    case Kind::Map:
        break;
    }

    refuse(subject, expected);
}

core::Json PropertyJson::write(const core::TypeDescriptor::Property& property, const core::Variant& value) {
    return writeValue(property, value);
}

core::Json PropertyJson::writeValue(const core::TypeDescriptor::Property& property, const core::Variant& value) {
    using Kind = core::Variant::Kind;
    switch (value.getKind()) {
    case Kind::Null:
        return nullptr;
    case Kind::Bool:
        return value.getBool();
    case Kind::Integer:
        if (property.isEnum()) {
            return std::string(property.getEnumName(value.getInteger()));
        }

        return value.getInteger();
    case Kind::Number:
        return writeNumber(property, value.getNumber());
    case Kind::String:
        return value.getString();
    case Kind::Vec2: {
        const math::Vec2 vector = value.getVec2();
        return core::Json::array({writeNumber(property, vector.x), writeNumber(property, vector.y)});
    }
    case Kind::Vec3: {
        const math::Vec3 vector = value.getVec3();
        return core::Json::array({writeNumber(property, vector.x), writeNumber(property, vector.y), writeNumber(property, vector.z)});
    }
    case Kind::Vec4: {
        const math::Vec4 vector = value.getVec4();
        return core::Json::array({writeNumber(property, vector.x), writeNumber(property, vector.y), writeNumber(property, vector.z), writeNumber(property, vector.w)});
    }
    case Kind::Dvec3: {
        const math::DVec3 vector = value.getDVec3();
        return core::Json::array({writeNumber(property, vector.x), writeNumber(property, vector.y), writeNumber(property, vector.z)});
    }
    case Kind::Quat: {
        const math::Quat rotation = value.getQuat();
        return core::Json::array({writeNumber(property, rotation.x), writeNumber(property, rotation.y), writeNumber(property, rotation.z), writeNumber(property, rotation.w)});
    }
    case Kind::Color: {
        const math::Color color = value.getColor();
        std::string text = color.toHex();
        if (math::Color::parse(text) == color) {
            return text;
        }

        return core::Json::array({writeNumber(property, color.r), writeNumber(property, color.g), writeNumber(property, color.b), writeNumber(property, color.a)});
    }
    case Kind::List: {
        core::Json items = core::Json::array();
        for (const core::Variant& item : value.getList()) {
            items.push_back(writeValue(property, item));
        }

        return items;
    }
    case Kind::Object:
    case Kind::Map:
        break;
    }

    throw std::invalid_argument("The property \"" + property.getName() + "\" holds a value that a saved node cannot keep.");
}

void PropertyJson::refuseNotANumber(const core::TypeDescriptor::Property& property) {
    throw std::invalid_argument("The property \"" + property.getName() + "\" holds a value that is not a number.");
}

core::Json PropertyJson::writeNumber(const core::TypeDescriptor::Property& property, double value) {
    if (std::isnan(value)) {
        refuseNotANumber(property);
    }

    if (std::isinf(value)) {
        return value > 0.0 ? kInfinity : kNegativeInfinity;
    }

    return value;
}

} // namespace haylen::nodes
