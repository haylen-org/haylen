#pragma once

#include <cstddef>
#include <format>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::core {

// Converts the values that cross the plugin contract between their C forms and the types of the C++ layer. Texts and bytes are borrowed both ways, so a converted value lives as long as the value it came from.
class ContractValues final {
  public:
    [[nodiscard]] static HaylenString toC(std::string_view value) noexcept {
        return {value.data(), value.size()};
    }
    [[nodiscard]] static std::string_view fromC(HaylenString value) noexcept {
        return value.size == 0 ? std::string_view() : std::string_view(value.data, value.size);
    }

    [[nodiscard]] static HaylenBytes toC(std::span<const std::byte> value) noexcept {
        return {value.data(), value.size()};
    }
    [[nodiscard]] static std::span<const std::byte> fromC(HaylenBytes value) noexcept {
        return value.size == 0 ? std::span<const std::byte>() : std::span<const std::byte>(static_cast<const std::byte*>(value.data), value.size);
    }

    [[nodiscard]] static HaylenVec2 toC(math::Vec2 value) noexcept {
        return {value.x, value.y};
    }
    [[nodiscard]] static math::Vec2 fromC(HaylenVec2 value) noexcept {
        return {value.x, value.y};
    }

    [[nodiscard]] static HaylenVec3 toC(math::Vec3 value) noexcept {
        return {value.x, value.y, value.z};
    }
    [[nodiscard]] static math::Vec3 fromC(HaylenVec3 value) noexcept {
        return {value.x, value.y, value.z};
    }

    [[nodiscard]] static HaylenDVec3 toC(math::DVec3 value) noexcept {
        return {value.x, value.y, value.z};
    }
    [[nodiscard]] static math::DVec3 fromC(HaylenDVec3 value) noexcept {
        return {value.x, value.y, value.z};
    }

    [[nodiscard]] static HaylenVec4 toC(math::Vec4 value) noexcept {
        return {value.x, value.y, value.z, value.w};
    }
    [[nodiscard]] static math::Vec4 fromC(HaylenVec4 value) noexcept {
        return {value.x, value.y, value.z, value.w};
    }

    [[nodiscard]] static HaylenQuat toC(math::Quat value) noexcept {
        return {value.x, value.y, value.z, value.w};
    }
    // A quaternion of only zeros is no rotation, so it stands for the one that turns nothing, and a struct of C that nobody filled means the same as one of C++.
    [[nodiscard]] static math::Quat fromC(HaylenQuat value) noexcept {
        if (value.x == 0.0F && value.y == 0.0F && value.z == 0.0F && value.w == 0.0F) {
            return {};
        }

        math::Quat result;
        result.x = value.x;
        result.y = value.y;
        result.z = value.z;
        result.w = value.w;
        return result;
    }

    [[nodiscard]] static HaylenMat3 toC(const math::Mat3& value) noexcept {
        HaylenMat3 result{};
        for (std::size_t index = 0; index < value.values.size(); ++index) {
            result.values[index] = value.values[index];
        }
        return result;
    }
    [[nodiscard]] static math::Mat3 fromC(const HaylenMat3& value) noexcept {
        math::Mat3 result;
        for (std::size_t index = 0; index < result.values.size(); ++index) {
            result.values[index] = value.values[index];
        }
        return result;
    }

    [[nodiscard]] static HaylenMat4 toC(const math::Mat4& value) noexcept {
        HaylenMat4 result{};
        for (std::size_t index = 0; index < value.values.size(); ++index) {
            result.values[index] = value.values[index];
        }
        return result;
    }
    [[nodiscard]] static math::Mat4 fromC(const HaylenMat4& value) noexcept {
        math::Mat4 result;
        for (std::size_t index = 0; index < result.values.size(); ++index) {
            result.values[index] = value.values[index];
        }
        return result;
    }

    [[nodiscard]] static HaylenRect toC(math::Rect2D value) noexcept {
        return {value.x, value.y, value.width, value.height};
    }
    [[nodiscard]] static math::Rect2D fromC(HaylenRect value) noexcept {
        return {value.x, value.y, value.width, value.height};
    }

    [[nodiscard]] static HaylenColor toC(math::Color value) noexcept {
        return {value.r, value.g, value.b, value.a};
    }
    [[nodiscard]] static math::Color fromC(HaylenColor value) noexcept {
        return {value.r, value.g, value.b, value.a};
    }

    [[nodiscard]] static HaylenTransform2D toC(math::Transform2D value) noexcept {
        return {value.a, value.b, value.c, value.d, value.tx, value.ty};
    }
    [[nodiscard]] static math::Transform2D fromC(HaylenTransform2D value) noexcept {
        return {value.a, value.b, value.c, value.d, value.tx, value.ty};
    }

    [[nodiscard]] static HaylenBox3D toC(const math::Box3D& value) noexcept {
        return {toC(value.min), toC(value.max)};
    }
    [[nodiscard]] static math::Box3D fromC(const HaylenBox3D& value) noexcept {
        return {.min = fromC(value.min), .max = fromC(value.max)};
    }

    // The text, the list and the map of a variant stay in the variant, so the converted value lives as long as the variant. The receiver may keep the value, so an object is refused, also inside a list or a map.
    [[nodiscard]] static HaylenVariant toC(const Variant& value) {
        if (!value.canCross()) {
            throwKeptObject();
        }

        return value.getContractValue();
    }

    // Converts a value of a call that may hand over an object for its length, such as the value of a property, where no object is null. An object inside a list or a map is refused, since the copies of a list and a map share and keep it.
    [[nodiscard]] static HaylenVariant toCallVariant(const Variant& value) {
        if (value.getKind() != Variant::Kind::Object) {
            return toC(value);
        }

        const Variant::Object object = value.getObject();
        HaylenVariant result{};
        if (object.pointer == nullptr) {
            return result;
        }

        if (!object.typeId) {
            throw ContractError(HAYLEN_RESULT_INVALID, "The object has no type of the type registry, so plugins cannot read it. Register its type first.");
        }

        result.kind = HAYLEN_VARIANT_INSTANCE;
        result.value.instance = {.type = *object.typeId, .pointer = const_cast<void*>(object.pointer)};
        return result;
    }

    // Converts a value back, whose object knows only the id of its type until `TypeRegistry::resolve` finds the C++ type.
    [[nodiscard]] static Variant fromCallVariant(const HaylenVariant& value) {
        if (value.kind != HAYLEN_VARIANT_INSTANCE) {
            return fromC(value);
        }

        const HaylenInstance instance = value.value.instance;
        return instance.pointer == nullptr ? Variant() : Variant::fromObject({.type = nullptr, .pointer = instance.pointer, .typeId = instance.type});
    }

    [[nodiscard]] static Variant fromC(const HaylenVariant& value) {
        switch (value.kind) {
        case HAYLEN_VARIANT_NULL:
            return {};
        case HAYLEN_VARIANT_BOOL:
            return Variant::fromBool(value.value.boolean);
        case HAYLEN_VARIANT_INTEGER:
            return Variant::fromInteger(value.value.integer);
        case HAYLEN_VARIANT_NUMBER:
            return Variant::fromNumber(value.value.number);
        case HAYLEN_VARIANT_STRING:
            return Variant::fromString(std::string(fromC(value.value.string)));
        case HAYLEN_VARIANT_VEC2:
            return Variant::fromVec2(fromC(value.value.vec2));
        case HAYLEN_VARIANT_VEC3:
            return Variant::fromVec3(fromC(value.value.vec3));
        case HAYLEN_VARIANT_VEC4:
            return Variant::fromVec4(fromC(value.value.vec4));
        case HAYLEN_VARIANT_QUAT:
            return Variant::fromQuat(fromC(value.value.quat));
        case HAYLEN_VARIANT_COLOR:
            return Variant::fromColor(fromC(value.value.color));
        case HAYLEN_VARIANT_LIST:
            return fromC(value.value.list);
        case HAYLEN_VARIANT_MAP:
            return fromC(value.value.map);
        case HAYLEN_VARIANT_DVEC3:
            return Variant::fromDVec3(fromC(value.value.dvec3));
        case HAYLEN_VARIANT_INSTANCE:
            throwKeptObject();
        default:
            throw ContractError(HAYLEN_RESULT_INVALID, std::format("The value has the kind {}, which this version of Haylen does not know.", value.kind));
        }
    }

  private:
    [[noreturn]] static void throwKeptObject() {
        throw ContractError(HAYLEN_RESULT_INVALID, "An object lasts only for the call that hands it out, so nothing can keep it, and a list or a map cannot hold it. Pass the object itself to \"read\", \"write\" or \"invoke\" of the type registry, or keep its handle.");
    }

    [[nodiscard]] static Variant fromC(const HaylenVariantList& list) {
        std::vector<Variant> items;
        items.reserve(list.count);
        for (std::size_t index = 0; index < list.count; ++index) {
            items.push_back(fromC(list.items[index]));
        }

        return Variant::fromList(std::move(items));
    }

    // The engine sorts the keys of a map that comes from C, and a map that holds a key twice fails as an invalid value.
    [[nodiscard]] static Variant fromC(const HaylenVariantMap& map) {
        std::vector<std::pair<std::string, Variant>> entries;
        entries.reserve(map.count);
        for (std::size_t index = 0; index < map.count; ++index) {
            entries.emplace_back(std::string(fromC(map.keys[index])), fromC(map.values[index]));
        }

        try {
            return Variant::fromMap(std::move(entries));
        } catch (const std::invalid_argument& failure) {
            throw ContractError(HAYLEN_RESULT_INVALID, failure.what());
        }
    }
};

} // namespace haylen::core
