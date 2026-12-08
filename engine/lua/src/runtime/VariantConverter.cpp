#include "haylen/lua/VariantConverter.hpp"

#include <lua.hpp>

#include <cstdint>
#include <stdexcept>
#include <string>

#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua {

std::unordered_map<std::type_index, VariantConverter::ObjectPusher>& VariantConverter::objects = *new std::unordered_map<std::type_index, ObjectPusher>();

void VariantConverter::push(lua_State* L, const haylen::core::Variant& value) {
    switch (value.getKind()) {
    case haylen::core::Variant::Kind::Null:
        lua_pushnil(L);
        return;
    case haylen::core::Variant::Kind::Bool:
        lua_pushboolean(L, value.getBool() ? 1 : 0);
        return;
    case haylen::core::Variant::Kind::Integer:
        lua_pushinteger(L, static_cast<lua_Integer>(value.getInteger()));
        return;
    case haylen::core::Variant::Kind::Number:
        lua_pushnumber(L, static_cast<lua_Number>(value.getNumber()));
        return;
    case haylen::core::Variant::Kind::String:
        lua::Stack::push(L, value.getString());
        return;
    case haylen::core::Variant::Kind::Vec2:
        lua::Stack::push(L, value.getVec2());
        return;
    case haylen::core::Variant::Kind::Vec3:
        lua::Stack::push(L, value.getVec3());
        return;
    case haylen::core::Variant::Kind::Vec4:
        lua::Stack::push(L, value.getVec4());
        return;
    case haylen::core::Variant::Kind::Quat:
        lua::Stack::push(L, value.getQuat());
        return;
    case haylen::core::Variant::Kind::Color:
        lua::Stack::push(L, value.getColor());
        return;
    case haylen::core::Variant::Kind::Object:
        pushObject(L, value.getObject());
        return;
    }
}

void VariantConverter::pushProperty(lua_State* L, const haylen::core::TypeDescriptor::Property& property, const haylen::core::Variant& value) {
    if (property.isEnum() && !value.isNil()) {
        lua::Stack::push(L, property.getEnumName(value.getInteger()));
        return;
    }

    push(L, value);
}

haylen::core::Variant VariantConverter::read(lua_State* L, int index, haylen::core::Variant::Kind kind) {
    if (lua_isnil(L, index)) {
        return {};
    }

    switch (kind) {
    case haylen::core::Variant::Kind::Vec2:
        return haylen::core::Variant::fromVec2(lua::Stack::read<haylen::math::Vec2>(L, index));
    case haylen::core::Variant::Kind::Vec3:
        return haylen::core::Variant::fromVec3(lua::Stack::read<haylen::math::Vec3>(L, index));
    case haylen::core::Variant::Kind::Vec4:
        return haylen::core::Variant::fromVec4(lua::Stack::read<haylen::math::Vec4>(L, index));
    case haylen::core::Variant::Kind::Quat:
        return haylen::core::Variant::fromQuat(lua::Stack::read<haylen::math::Quat>(L, index));
    case haylen::core::Variant::Kind::Color:
        return haylen::core::Variant::fromColor(lua::Stack::read<haylen::math::Color>(L, index));
    default:
        break;
    }

    switch (lua_type(L, index)) {
    case LUA_TBOOLEAN:
        return haylen::core::Variant::fromBool(lua_toboolean(L, index) != 0);
    case LUA_TNUMBER:
        if (lua_isinteger(L, index) != 0) {
            return haylen::core::Variant::fromInteger(static_cast<std::int64_t>(lua_tointeger(L, index)));
        }
        return haylen::core::Variant::fromNumber(static_cast<double>(lua_tonumber(L, index)));
    case LUA_TSTRING:
        return haylen::core::Variant::fromString(lua::Stack::read<std::string>(L, index));
    default:
        luaL_error(L, "Expected a boolean, a number or a string, got a %s.", luaL_typename(L, index));
        return {};
    }
}

void VariantConverter::pushFields(lua_State* L, const haylen::core::TypeDescriptor& type, const void* object) {
    lua_newtable(L);
    for (const haylen::core::TypeDescriptor* level = &type; level != nullptr; level = level->getBase()) {
        for (const haylen::core::TypeDescriptor::Property& property : level->getProperties()) {
            const haylen::core::Variant value = type.read(object, property);
            if (value.isNil()) {
                continue;
            }

            pushProperty(L, property, value);
            lua_setfield(L, -2, property.getName().c_str());
        }
    }
}

// A null object is nil, and an object of a type that no binding pushes is a defect of the engine, since every object that reaches Lua has a binding.
void VariantConverter::pushObject(lua_State* L, const haylen::core::Variant::Object& object) {
    if (object.pointer == nullptr) {
        lua_pushnil(L);
        return;
    }

    const auto found = object.type != nullptr ? objects.find(std::type_index(*object.type)) : objects.end();
    if (found == objects.end()) {
        throw std::logic_error("Haylen hit an internal error: a value refers to an object that Lua cannot show. Please report it.");
    }

    found->second(L, object.pointer);
}

} // namespace haylen::lua
