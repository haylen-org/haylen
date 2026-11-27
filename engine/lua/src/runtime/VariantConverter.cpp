#include "haylen/lua/VariantConverter.hpp"

#include <lua.hpp>

#include <stdexcept>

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
