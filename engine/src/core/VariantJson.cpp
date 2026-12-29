#include "core/VariantJson.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace haylen::core {

Json VariantJson::toJson(const Variant& value) {
    switch (value.getKind()) {
    case Variant::Kind::Null:
        return nullptr;
    case Variant::Kind::Boolean:
        return value.getBool();
    case Variant::Kind::Integer:
        return value.getInteger();
    case Variant::Kind::Number:
        return value.getNumber();
    case Variant::Kind::String:
        return value.getString();
    case Variant::Kind::Vec2:
        return Json::array({value.getVec2().x, value.getVec2().y});
    case Variant::Kind::Vec3:
        return Json::array({value.getVec3().x, value.getVec3().y, value.getVec3().z});
    case Variant::Kind::Vec4:
        return Json::array({value.getVec4().x, value.getVec4().y, value.getVec4().z, value.getVec4().w});
    case Variant::Kind::Dvec3:
        return Json::array({value.getDVec3().x, value.getDVec3().y, value.getDVec3().z});
    case Variant::Kind::Quat:
        return Json::array({value.getQuat().x, value.getQuat().y, value.getQuat().z, value.getQuat().w});
    case Variant::Kind::Color:
        return value.getColor().toHex();
    case Variant::Kind::Object:
        throw std::invalid_argument("An object of the app has no form as text.");
    case Variant::Kind::List: {
        Json list = Json::array();
        for (const Variant& item : value.getList()) {
            list.push_back(toJson(item));
        }

        return list;
    }
    case Variant::Kind::Map: {
        Json map = Json::object();
        const auto keys = value.getKeys();
        const auto values = value.getValues();
        for (std::size_t index = 0; index < keys.size(); ++index) {
            map[keys[index]] = toJson(values[index]);
        }

        return map;
    }
    }

    throw std::invalid_argument("A value of the app has a kind that the inspector does not know.");
}

Variant VariantJson::fromJson(const Json& value) {
    switch (value.type()) {
    case Json::value_t::null:
        return {};
    case Json::value_t::boolean:
        return Variant::fromBool(value.get<bool>());
    case Json::value_t::number_integer:
        return Variant::fromInteger(value.get<std::int64_t>());
    case Json::value_t::number_unsigned:
        if (value.get<std::uint64_t>() > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
            return Variant::fromNumber(value.get<double>());
        }

        return Variant::fromInteger(value.get<std::int64_t>());
    case Json::value_t::number_float:
        return Variant::fromNumber(value.get<double>());
    case Json::value_t::string:
        return Variant::fromString(value.get<std::string>());
    case Json::value_t::array: {
        std::vector<Variant> items;
        items.reserve(value.size());
        for (const Json& item : value) {
            items.push_back(fromJson(item));
        }

        return Variant::fromList(std::move(items));
    }
    case Json::value_t::object: {
        std::vector<std::pair<std::string, Variant>> entries;
        entries.reserve(value.size());
        for (const auto& [key, item] : value.items()) {
            entries.emplace_back(key, fromJson(item));
        }

        return Variant::fromMap(std::move(entries));
    }
    default:
        throw std::invalid_argument("A value of the inspector must be JSON without binary data.");
    }
}

} // namespace haylen::core
