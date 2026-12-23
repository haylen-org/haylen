#include "haylen/nodes/PropertyJson.hpp"

#include <cmath>
#include <cstddef>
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
        if (value.is_number()) {
            static_cast<void>(toFloat(subject, value));
            return core::Variant::fromNumber(value.get<double>());
        }
        break;
    case Kind::String:
        if (value.is_string()) {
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
    const core::Json& item = value[index];
    if (!item.is_number()) {
        refuse(subject, "an array of numbers");
    }

    return toFloat(subject, item);
}

// A property that takes a value without end, such as the far plane of a camera, holds the infinity that a script gives it, while a finite number past the range of floats has no float to become.
float PropertyJson::toFloat(const Subject& subject, const core::Json& value) {
    if (const auto number = value.get<double>(); !std::isfinite(number)) {
        return static_cast<float>(number);
    }

    try {
        return core::JsonNumber::toFloat(value);
    } catch (const std::invalid_argument& error) {
        throw std::invalid_argument("The property \"" + subject.property.getName() + "\" of the \"" + std::string(subject.owner) + "\" component does not fit. " + error.what());
    }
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
        expected = "a text";
        break;
    case Kind::Vec2:
        expected = "an array of 2 numbers";
        break;
    case Kind::Vec3:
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
        return value.getNumber();
    case Kind::String:
        return value.getString();
    case Kind::Vec2: {
        const math::Vec2 vector = value.getVec2();
        return core::Json::array({vector.x, vector.y});
    }
    case Kind::Vec3: {
        const math::Vec3 vector = value.getVec3();
        return core::Json::array({vector.x, vector.y, vector.z});
    }
    case Kind::Vec4: {
        const math::Vec4 vector = value.getVec4();
        return core::Json::array({vector.x, vector.y, vector.z, vector.w});
    }
    case Kind::Quat: {
        const math::Quat rotation = value.getQuat();
        return core::Json::array({rotation.x, rotation.y, rotation.z, rotation.w});
    }
    case Kind::Color:
        return value.getColor().toHex();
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

} // namespace haylen::nodes
