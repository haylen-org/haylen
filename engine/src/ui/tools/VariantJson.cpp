#include "ui/tools/VariantJson.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/ui/tools/PropertyEditors.hpp"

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

std::optional<core::Variant> VariantJson::fromJson(const core::Json& value, std::string_view type) {
    using Kind = core::Variant::Kind;
    if (type == PropertyEditors::kChoice) {
        if (!value.is_string()) {
            return std::nullopt;
        }

        return core::Variant::fromString(value.get<std::string>());
    }

    const std::optional<Kind> kind = core::EnumNames<Kind>::fromName(type);
    if (!kind) {
        return fromJson(value);
    }

    switch (*kind) {
    case Kind::Bool:
        if (!value.is_boolean()) {
            return std::nullopt;
        }

        return core::Variant::fromBool(value.get<bool>());
    case Kind::Integer:
        if (!value.is_number_integer()) {
            return std::nullopt;
        }

        return fromJson(value);
    case Kind::Number:
        if (!value.is_number()) {
            return std::nullopt;
        }

        return core::Variant::fromNumber(value.get<double>());
    case Kind::String:
        if (!value.is_string()) {
            return std::nullopt;
        }

        return core::Variant::fromString(value.get<std::string>());
    case Kind::Color: {
        const std::optional<math::Color> color = value.is_string() ? math::Color::parse(value.get_ref<const std::string&>()) : std::nullopt;
        if (!color) {
            return std::nullopt;
        }

        return core::Variant::fromColor(*color);
    }
    case Kind::Vec2:
    case Kind::Vec3:
    case Kind::Vec4:
    case Kind::Quat:
        return readVector(value, *kind);
    default:
        return fromJson(value);
    }
}

std::optional<core::Variant> VariantJson::readVector(const core::Json& value, core::Variant::Kind kind) {
    using Kind = core::Variant::Kind;
    const std::size_t count = kind == Kind::Vec2 ? 2 : kind == Kind::Vec3 ? 3 : 4;
    if (!value.is_array() || value.size() != count) {
        return std::nullopt;
    }

    std::array<float, 4> parts{};
    for (std::size_t index = 0; index < count; ++index) {
        if (!value[index].is_number()) {
            return std::nullopt;
        }

        parts[index] = value[index].get<float>();
    }

    switch (kind) {
    case Kind::Vec2:
        return core::Variant::fromVec2({.x = parts[0], .y = parts[1]});
    case Kind::Vec3:
        return core::Variant::fromVec3({.x = parts[0], .y = parts[1], .z = parts[2]});
    case Kind::Vec4:
        return core::Variant::fromVec4({.x = parts[0], .y = parts[1], .z = parts[2], .w = parts[3]});
    default:
        return core::Variant::fromQuat({.x = parts[0], .y = parts[1], .z = parts[2], .w = parts[3]});
    }
}

} // namespace haylen::ui
