#include "3d/graphics/BehaviorValue3DConverter.hpp"

#include <lua.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <stdexcept>

#include "haylen/3d/nodes/BehaviorReference3D.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::lua::graphics3d {

using haylen::nodes3d::BehaviorReference3D;
using haylen::nodes3d::BehaviorValue3D;
using ValueType = BehaviorValue3D::Type;

void BehaviorValue3DConverter::push(lua_State* L, const BehaviorValue3D& value) {
    switch (value.type) {
    case ValueType::Bool:
        lua::Stack::push(L, value.getBool());
        return;
    case ValueType::Float:
        lua::Stack::push(L, value.getFloat());
        return;
    case ValueType::Float2:
        lua::Stack::push(L, value.getVec2());
        return;
    case ValueType::Float3:
        lua::Stack::push(L, value.getVec3());
        return;
    case ValueType::Float4:
        lua::Stack::push(L, value.getVec4());
        return;
    case ValueType::Float2x2:
        lua_createtable(L, 4, 0);
        for (std::size_t index = 0; index < 4; ++index) {
            lua::Stack::push(L, value.numbers[index]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
        }

        return;
    case ValueType::Float3x3: {
        haylen::math::Mat3 matrix;
        std::ranges::transform(value.numbers.begin(), value.numbers.begin() + 9, matrix.values.begin(), [](double number) { return static_cast<float>(number); });
        lua::Stack::push(L, matrix);
        return;
    }
    case ValueType::Float4x4: {
        haylen::math::Mat4 matrix;
        std::ranges::transform(value.numbers, matrix.values.begin(), [](double number) { return static_cast<float>(number); });
        lua::Stack::push(L, matrix);
        return;
    }
    case ValueType::Int:
        lua::Stack::push(L, value.getInt());
        return;
    case ValueType::Ref:
        if (!value.reference.isNull()) {
            lua::Stack::push(L, value.reference.toText());
            return;
        }

        break;
    case ValueType::Custom:
        break;
    }

    lua_pushnil(L);
}

BehaviorValue3D BehaviorValue3DConverter::read(lua_State* L, int index, ValueType type, std::string_view what) {
    switch (type) {
    case ValueType::Bool:
        if (lua_isboolean(L, index)) {
            return BehaviorValue3D::fromBool(lua_toboolean(L, index) != 0);
        }

        break;
    case ValueType::Float:
        if (lua_type(L, index) == LUA_TNUMBER) {
            return BehaviorValue3D::fromFloat(lua_tonumber(L, index));
        }

        break;
    case ValueType::Int: {
        int whole = 0;
        const lua_Integer number = lua_type(L, index) == LUA_TNUMBER ? lua_tointegerx(L, index, &whole) : 0;
        if (whole != 0 && number >= std::numeric_limits<std::int32_t>::min() && number <= std::numeric_limits<std::int32_t>::max()) {
            return BehaviorValue3D::fromInt(static_cast<std::int32_t>(number));
        }

        break;
    }
    case ValueType::Float2:
        if (lua::Stack::is<haylen::math::Vec2>(L, index)) {
            return BehaviorValue3D::fromVec2(lua::Stack::read<haylen::math::Vec2>(L, index));
        }

        break;
    case ValueType::Float3:
        if (lua::Stack::is<haylen::math::Vec3>(L, index)) {
            return BehaviorValue3D::fromVec3(lua::Stack::read<haylen::math::Vec3>(L, index));
        }

        break;
    case ValueType::Float4:
        return readVec4(L, index, what);
    case ValueType::Float2x2:
        return readMatrix2(L, index, what);
    case ValueType::Float3x3:
        if (lua::Stack::is<haylen::math::Mat3>(L, index)) {
            const auto matrix = lua::Stack::read<haylen::math::Mat3>(L, index);
            BehaviorValue3D value = BehaviorValue3D::getZero(type);
            std::ranges::copy(matrix.values, value.numbers.begin());
            return value;
        }

        break;
    case ValueType::Float4x4:
        if (lua::Stack::is<haylen::math::Mat4>(L, index)) {
            return BehaviorValue3D::fromMat4(lua::Stack::read<haylen::math::Mat4>(L, index));
        }

        break;
    case ValueType::Ref:
        return readReference(L, index, what);
    case ValueType::Custom:
        break;
    }

    refuse(type, what);
}

BehaviorValue3D BehaviorValue3DConverter::readVec4(lua_State* L, int index, std::string_view what) {
    if (const auto* color = lua::Userdata::test<haylen::math::Color>(L, index)) {
        return BehaviorValue3D::fromVec4({color->r, color->g, color->b, color->a});
    }

    if (const auto* rotation = lua::Userdata::test<haylen::math::Quat>(L, index)) {
        return BehaviorValue3D::fromQuat(*rotation);
    }

    if (!lua::Stack::is<haylen::math::Vec4>(L, index)) {
        refuse(ValueType::Float4, what);
    }

    return BehaviorValue3D::fromVec4(lua::Stack::read<haylen::math::Vec4>(L, index));
}

BehaviorValue3D BehaviorValue3DConverter::readMatrix2(lua_State* L, int index, std::string_view what) {
    constexpr lua_Unsigned kCount = 4;
    if (!lua_istable(L, index) || lua_rawlen(L, index) != kCount) {
        refuse(ValueType::Float2x2, what);
    }

    BehaviorValue3D value = BehaviorValue3D::getZero(ValueType::Float2x2);
    const int table = lua_absindex(L, index);
    for (std::size_t place = 0; place < kCount; ++place) {
        if (lua_rawgeti(L, table, static_cast<lua_Integer>(place + 1)) != LUA_TNUMBER) {
            refuse(ValueType::Float2x2, what);
        }

        value.numbers[place] = lua_tonumber(L, -1);
        lua_pop(L, 1);
    }

    return value;
}

BehaviorValue3D BehaviorValue3DConverter::readReference(lua_State* L, int index, std::string_view what) {
    if (lua_isnoneornil(L, index)) {
        return BehaviorValue3D::fromReference({});
    }

    if (lua_type(L, index) != LUA_TSTRING) {
        refuse(ValueType::Ref, what);
    }

    const std::optional<BehaviorReference3D> reference = BehaviorReference3D::fromText(lua::Stack::read<std::string_view>(L, index));
    if (!reference) {
        refuse(ValueType::Ref, what);
    }

    return BehaviorValue3D::fromReference(*reference);
}

std::string_view BehaviorValue3DConverter::describe(ValueType type) noexcept {
    switch (type) {
    case ValueType::Bool:
        return "a boolean";
    case ValueType::Float:
        return "a number";
    case ValueType::Float2:
        return "a Vec2";
    case ValueType::Float3:
        return "a Vec3";
    case ValueType::Float4:
        return "a Vec4, a Quat or a Color";
    case ValueType::Float2x2:
        return "a list of the 4 numbers of a matrix, one column after another";
    case ValueType::Float3x3:
        return "a Mat3";
    case ValueType::Float4x4:
        return "a Mat4";
    case ValueType::Int:
        return "a whole number of 32 bits";
    case ValueType::Ref:
        return "the pointer of an object of the model, such as \"/nodes/3\"";
    case ValueType::Custom:
        break;
    }

    return "no value, since the extension that defines its type gives it none";
}

void BehaviorValue3DConverter::refuse(ValueType type, std::string_view what) {
    throw std::invalid_argument(std::format("{} needs {}.", what, describe(type)));
}

} // namespace haylen::lua::graphics3d
