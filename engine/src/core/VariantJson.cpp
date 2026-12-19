#include "haylen/core/VariantJson.hpp"

#include <cstdint>
#include <format>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace haylen::core {

Json VariantJson::write(const Variant& value) {
    switch (value.getKind()) {
    case Variant::Kind::Null:
        return nullptr;
    case Variant::Kind::Bool:
        return value.getBool();
    case Variant::Kind::Integer:
        return value.getInteger();
    case Variant::Kind::Number:
        return value.getNumber();
    case Variant::Kind::String:
        return value.getString();
    case Variant::Kind::Vec2: {
        const math::Vec2 vector = value.getVec2();
        return Json::array({vector.x, vector.y});
    }
    case Variant::Kind::Vec3: {
        const math::Vec3 vector = value.getVec3();
        return Json::array({vector.x, vector.y, vector.z});
    }
    case Variant::Kind::Vec4: {
        const math::Vec4 vector = value.getVec4();
        return Json::array({vector.x, vector.y, vector.z, vector.w});
    }
    case Variant::Kind::Quat: {
        const math::Quat rotation = value.getQuat();
        return Json::array({rotation.x, rotation.y, rotation.z, rotation.w});
    }
    case Variant::Kind::Color: {
        const math::Color color = value.getColor();
        return Json::array({color.r, color.g, color.b, color.a});
    }
    case Variant::Kind::Object:
        throw std::invalid_argument("A reference to an object of the app has no form in a file.");
    case Variant::Kind::List: {
        Json items = Json::array();
        for (const Variant& item : value.getList()) {
            items.push_back(write(item));
        }

        return items;
    }
    case Variant::Kind::Map: {
        Json entries = Json::object();
        const std::span<const std::string> keys = value.getKeys();
        const std::span<const Variant> values = value.getValues();
        for (std::size_t index = 0; index < keys.size(); ++index) {
            entries[keys[index]] = write(values[index]);
        }

        return entries;
    }
    }

    return nullptr;
}

Json VariantJson::write(const TypeDescriptor::Property& property, const Variant& value) {
    if (property.isEnum() && value.getKind() == Variant::Kind::Integer) {
        return std::string(property.getEnumName(value.getInteger()));
    }

    return write(value);
}

Variant VariantJson::read(const Json& value) {
    if (value.is_null()) {
        return {};
    }
    if (value.is_boolean()) {
        return Variant::fromBool(value.get<bool>());
    }
    if (value.is_number_unsigned()) {
        return Variant::of(value.get<std::uint64_t>());
    }
    if (value.is_number_integer()) {
        return Variant::fromInteger(value.get<std::int64_t>());
    }
    if (value.is_number()) {
        return Variant::fromNumber(value.get<double>());
    }
    if (value.is_string()) {
        return Variant::fromString(value.get<std::string>());
    }

    if (value.is_array()) {
        std::vector<Variant> items;
        items.reserve(value.size());
        for (const Json& item : value) {
            items.push_back(read(item));
        }

        return Variant::fromList(std::move(items));
    }

    std::vector<std::pair<std::string, Variant>> entries;
    entries.reserve(value.size());
    for (const auto& [key, item] : value.items()) {
        entries.emplace_back(key, read(item));
    }

    return Variant::fromMap(std::move(entries));
}

Variant VariantJson::read(const TypeDescriptor::Property& property, const Json& value) {
    if (property.isAny()) {
        return read(value);
    }
    if (property.isNullable() && value.is_null()) {
        return {};
    }
    if (property.isEnum() && value.is_string()) {
        return Variant::fromString(value.get<std::string>());
    }

    return readKind(property, value);
}

Variant VariantJson::readKind(const TypeDescriptor::Property& property, const Json& value) {
    const Variant::Kind kind = property.getKind();
    bool valid = false;
    switch (kind) {
    case Variant::Kind::Bool:
        valid = value.is_boolean();
        break;
    case Variant::Kind::Integer:
    case Variant::Kind::Number:
        valid = value.is_number();
        break;
    case Variant::Kind::String:
        valid = value.is_string();
        break;
    case Variant::Kind::Vec2:
        valid = isNumbers<2>(value);
        break;
    case Variant::Kind::Vec3:
        valid = isNumbers<3>(value);
        break;
    case Variant::Kind::Vec4:
    case Variant::Kind::Quat:
    case Variant::Kind::Color:
        valid = isNumbers<4>(value);
        break;
    case Variant::Kind::List:
        valid = value.is_array();
        break;
    case Variant::Kind::Map:
        valid = value.is_object();
        break;
    case Variant::Kind::Null:
    case Variant::Kind::Object:
        break;
    }

    if (!valid) {
        const std::string_view expected = property.isEnum() ? "one of the names of its values" : describeKind(kind);
        throw std::invalid_argument(std::format("The property \"{}\" of \"{}\" takes {}.", property.getName(), property.getOwner().getName(), expected));
    }

    switch (kind) {
    case Variant::Kind::Vec2:
        return Variant::fromVec2({value[0].get<float>(), value[1].get<float>()});
    case Variant::Kind::Vec3:
        return Variant::fromVec3({value[0].get<float>(), value[1].get<float>(), value[2].get<float>()});
    case Variant::Kind::Vec4:
        return Variant::fromVec4({value[0].get<float>(), value[1].get<float>(), value[2].get<float>(), value[3].get<float>()});
    case Variant::Kind::Quat:
        return Variant::fromQuat({.x = value[0].get<float>(), .y = value[1].get<float>(), .z = value[2].get<float>(), .w = value[3].get<float>()});
    case Variant::Kind::Color:
        return Variant::fromColor({value[0].get<float>(), value[1].get<float>(), value[2].get<float>(), value[3].get<float>()});
    case Variant::Kind::Null:
    case Variant::Kind::Bool:
    case Variant::Kind::Integer:
    case Variant::Kind::Number:
    case Variant::Kind::String:
    case Variant::Kind::Object:
    case Variant::Kind::List:
    case Variant::Kind::Map:
        break;
    }

    return read(value);
}

const char* VariantJson::describeKind(Variant::Kind kind) noexcept {
    switch (kind) {
    case Variant::Kind::Bool:
        return "true or false";
    case Variant::Kind::Integer:
        return "a whole number";
    case Variant::Kind::Number:
        return "a number";
    case Variant::Kind::String:
        return "a text";
    case Variant::Kind::Vec2:
        return "an array of two numbers";
    case Variant::Kind::Vec3:
        return "an array of three numbers";
    case Variant::Kind::Vec4:
        return "an array of four numbers";
    case Variant::Kind::Quat:
        return "an array of the four numbers x, y, z and w of a rotation";
    case Variant::Kind::Color:
        return "an array of the four numbers red, green, blue and alpha of a color";
    case Variant::Kind::List:
        return "an array";
    case Variant::Kind::Map:
        return "an object";
    case Variant::Kind::Null:
    case Variant::Kind::Object:
        break;
    }

    return "no value that a file holds";
}

} // namespace haylen::core
