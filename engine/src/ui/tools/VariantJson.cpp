#include "ui/tools/VariantJson.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace haylen::ui {

core::Json VariantJson::toJson(const core::Variant& value) {
    switch (value.getKind()) {
    case core::Variant::Kind::Null:
        return nullptr;
    case core::Variant::Kind::Bool:
        return value.getBool();
    case core::Variant::Kind::Integer:
        return value.getInteger();
    case core::Variant::Kind::Number:
        return value.getNumber();
    case core::Variant::Kind::String:
        return value.getString();
    case core::Variant::Kind::Vec2:
        return core::Json::array({value.getVec2().x, value.getVec2().y});
    case core::Variant::Kind::Vec3:
        return core::Json::array({value.getVec3().x, value.getVec3().y, value.getVec3().z});
    case core::Variant::Kind::Vec4:
        return core::Json::array({value.getVec4().x, value.getVec4().y, value.getVec4().z, value.getVec4().w});
    case core::Variant::Kind::Quat:
        return core::Json::array({value.getQuat().x, value.getQuat().y, value.getQuat().z, value.getQuat().w});
    case core::Variant::Kind::Color:
        return value.getColor().toHex();
    case core::Variant::Kind::Object:
        throw std::invalid_argument("An object of the app has no form as text.");
    case core::Variant::Kind::List: {
        core::Json list = core::Json::array();
        for (const core::Variant& item : value.getList()) {
            list.push_back(toJson(item));
        }

        return list;
    }
    case core::Variant::Kind::Map: {
        core::Json map = core::Json::object();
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

core::Variant VariantJson::fromJson(const core::Json& value) {
    switch (value.type()) {
    case core::Json::value_t::null:
        return {};
    case core::Json::value_t::boolean:
        return core::Variant::fromBool(value.get<bool>());
    case core::Json::value_t::number_integer:
        return core::Variant::fromInteger(value.get<std::int64_t>());
    case core::Json::value_t::number_unsigned:
        if (value.get<std::uint64_t>() > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
            return core::Variant::fromNumber(value.get<double>());
        }

        return core::Variant::fromInteger(value.get<std::int64_t>());
    case core::Json::value_t::number_float:
        return core::Variant::fromNumber(value.get<double>());
    case core::Json::value_t::string:
        return core::Variant::fromString(value.get<std::string>());
    case core::Json::value_t::array: {
        std::vector<core::Variant> items;
        items.reserve(value.size());
        for (const core::Json& item : value) {
            items.push_back(fromJson(item));
        }

        return core::Variant::fromList(std::move(items));
    }
    case core::Json::value_t::object: {
        std::vector<std::pair<std::string, core::Variant>> entries;
        entries.reserve(value.size());
        for (const auto& [key, item] : value.items()) {
            entries.emplace_back(key, fromJson(item));
        }

        return core::Variant::fromMap(std::move(entries));
    }
    default:
        throw std::invalid_argument("A value of the inspector must be JSON without binary data.");
    }
}

} // namespace haylen::ui
