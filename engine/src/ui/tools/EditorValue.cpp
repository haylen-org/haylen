#include "ui/tools/EditorValue.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <string>

#include "core/VariantJson.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/ui/tools/PropertyEditors.hpp"

namespace haylen::ui {

std::optional<core::Variant> EditorValue::read(const core::Json& value, std::string_view type) {
    using Kind = core::Variant::Kind;
    if (type == PropertyEditors::kChoice) {
        if (!value.is_string()) {
            return std::nullopt;
        }

        return core::Variant::fromString(value.get<std::string>());
    }

    const std::optional<Kind> kind = core::EnumNames<Kind>::fromName(type);
    if (!kind) {
        return core::VariantJson::fromJson(value);
    }

    switch (*kind) {
    case Kind::Boolean:
        if (!value.is_boolean()) {
            return std::nullopt;
        }

        return core::Variant::fromBool(value.get<bool>());
    case Kind::Integer:
        if (!value.is_number_integer()) {
            return std::nullopt;
        }

        return core::VariantJson::fromJson(value);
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
    case Kind::Dvec3:
    case Kind::Quat:
        return readVector(value, *kind);
    default:
        return core::VariantJson::fromJson(value);
    }
}

std::optional<core::Variant> EditorValue::readVector(const core::Json& value, core::Variant::Kind kind) {
    using Kind = core::Variant::Kind;
    const std::size_t count = kind == Kind::Vec2 ? 2 : kind == Kind::Vec3 || kind == Kind::Dvec3 ? 3 : 4;
    if (!value.is_array() || value.size() != count) {
        return std::nullopt;
    }

    std::array<double, 4> wide{};
    std::array<float, 4> parts{};
    for (std::size_t index = 0; index < count; ++index) {
        if (!value[index].is_number()) {
            return std::nullopt;
        }

        wide[index] = value[index].get<double>();
        parts[index] = static_cast<float>(wide[index]);
    }

    switch (kind) {
    case Kind::Vec2:
        return core::Variant::fromVec2({.x = parts[0], .y = parts[1]});
    case Kind::Vec3:
        return core::Variant::fromVec3({.x = parts[0], .y = parts[1], .z = parts[2]});
    case Kind::Dvec3:
        return core::Variant::fromDVec3({.x = wide[0], .y = wide[1], .z = wide[2]});
    case Kind::Vec4:
        return core::Variant::fromVec4({.x = parts[0], .y = parts[1], .z = parts[2], .w = parts[3]});
    default:
        return core::Variant::fromQuat({.x = parts[0], .y = parts[1], .z = parts[2], .w = parts[3]});
    }
}

} // namespace haylen::ui
