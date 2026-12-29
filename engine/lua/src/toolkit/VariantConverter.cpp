#include "haylen/lua/VariantConverter.hpp"

#include <lua.hpp>

#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/ValueCheck.hpp"

namespace haylen::lua {

std::unordered_map<std::type_index, VariantConverter::ObjectPusher>& VariantConverter::objects = *new std::unordered_map<std::type_index, ObjectPusher>();

void VariantConverter::push(lua_State* L, const haylen::core::Variant& value) {
    switch (value.getKind()) {
    case haylen::core::Variant::Kind::Null:
        lua_pushnil(L);
        return;
    case haylen::core::Variant::Kind::Boolean:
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
    case haylen::core::Variant::Kind::Dvec3:
        lua::Stack::push(L, value.getDVec3());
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
    case haylen::core::Variant::Kind::List: {
        const std::span<const haylen::core::Variant> items = value.getList();
        luaL_checkstack(L, 2, "The list is too deep to show.");
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t index = 0; index < items.size(); ++index) {
            push(L, items[index]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(index) + 1);
        }
        return;
    }
    case haylen::core::Variant::Kind::Map: {
        const std::span<const std::string> keys = value.getKeys();
        const std::span<const haylen::core::Variant> values = value.getValues();
        luaL_checkstack(L, 2, "The map is too deep to show.");
        lua_createtable(L, 0, static_cast<int>(keys.size()));
        for (std::size_t index = 0; index < keys.size(); ++index) {
            push(L, values[index]);
            lua_setfield(L, -2, keys[index].c_str());
        }
        return;
    }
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
    if (lua_isnoneornil(L, index)) {
        return {};
    }

    switch (kind) {
    case haylen::core::Variant::Kind::Vec2:
        return haylen::core::Variant::fromVec2(lua::Stack::read<haylen::math::Vec2>(L, index));
    case haylen::core::Variant::Kind::Vec3:
        return haylen::core::Variant::fromVec3(lua::Stack::read<haylen::math::Vec3>(L, index));
    case haylen::core::Variant::Kind::Vec4:
        return haylen::core::Variant::fromVec4(lua::Stack::read<haylen::math::Vec4>(L, index));
    case haylen::core::Variant::Kind::Dvec3:
        return haylen::core::Variant::fromDVec3(lua::Stack::read<haylen::math::DVec3>(L, index));
    case haylen::core::Variant::Kind::Quat:
        return haylen::core::Variant::fromQuat(lua::Stack::read<haylen::math::Quat>(L, index));
    case haylen::core::Variant::Kind::Color:
        return haylen::core::Variant::fromColor(lua::Stack::read<haylen::math::Color>(L, index));
    case haylen::core::Variant::Kind::List:
        ValueCheck::requireType(L, index, LUA_TTABLE);
        if (!isSequence(L, index)) {
            throw std::runtime_error("Expected a list, a table with the keys 1 to its length.");
        }
        return readList(L, lua_absindex(L, index), 0);
    case haylen::core::Variant::Kind::Map:
        ValueCheck::requireType(L, index, LUA_TTABLE);
        return readMap(L, lua_absindex(L, index), 0);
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
        throw std::runtime_error(std::format("Expected a boolean, a number or a string, got a {}.", luaL_typename(L, index)));
    }
}

haylen::core::Variant VariantConverter::readProperty(lua_State* L, int index, const haylen::core::TypeDescriptor::Property& property) {
    const std::optional<haylen::core::Variant::Kind> itemKind = property.getItemKind();
    if (!itemKind.has_value()) {
        return read(L, index, property.getKind());
    }

    const int list = lua_absindex(L, index);
    if (!lua_istable(L, list)) {
        return read(L, list);
    }

    if (!isSequence(L, list)) {
        throw std::runtime_error("Expected a list, a table with the keys 1 to its length.");
    }

    const auto length = static_cast<std::size_t>(lua_rawlen(L, list));
    std::vector<haylen::core::Variant> items;
    items.reserve(length);
    luaL_checkstack(L, 1, "The list is too deep to read.");
    for (std::size_t position = 1; position <= length; ++position) {
        lua_rawgeti(L, list, static_cast<lua_Integer>(position));
        items.push_back(read(L, -1, *itemKind));
        lua_pop(L, 1);
    }

    return haylen::core::Variant::fromList(std::move(items));
}

haylen::core::Variant VariantConverter::read(lua_State* L, int index) {
    return readValue(L, lua_absindex(L, index), 0);
}

haylen::core::Variant VariantConverter::readCallValue(lua_State* L, int index) {
    const std::optional<HaylenInstance> instance = RegisteredObjects::read(L, index);
    if (!instance) {
        return read(L, index);
    }

    const haylen::core::TypeDescriptor& type = Runtime::getEngine(L).getTypes().at(instance->type);
    return haylen::core::Variant::fromObject({.type = type.getType(), .pointer = instance->pointer, .typeId = instance->type});
}

haylen::core::Variant VariantConverter::readValue(lua_State* L, int index, int depth) {
    switch (lua_type(L, index)) {
    case LUA_TNONE:
    case LUA_TNIL:
        return {};
    case LUA_TBOOLEAN:
        return haylen::core::Variant::fromBool(lua_toboolean(L, index) != 0);
    case LUA_TNUMBER:
        if (lua_isinteger(L, index) != 0) {
            return haylen::core::Variant::fromInteger(static_cast<std::int64_t>(lua_tointeger(L, index)));
        }
        return haylen::core::Variant::fromNumber(static_cast<double>(lua_tonumber(L, index)));
    case LUA_TSTRING:
        return haylen::core::Variant::fromString(lua::Stack::read<std::string>(L, index));
    case LUA_TTABLE:
        return readTable(L, index, depth);
    default:
        break;
    }

    if (const haylen::math::Vec2* value = lua::Userdata::test<haylen::math::Vec2>(L, index)) {
        return haylen::core::Variant::fromVec2(*value);
    }
    if (const haylen::math::Vec3* value = lua::Userdata::test<haylen::math::Vec3>(L, index)) {
        return haylen::core::Variant::fromVec3(*value);
    }
    if (const haylen::math::Vec4* value = lua::Userdata::test<haylen::math::Vec4>(L, index)) {
        return haylen::core::Variant::fromVec4(*value);
    }
    if (const haylen::math::DVec3* value = lua::Userdata::test<haylen::math::DVec3>(L, index)) {
        return haylen::core::Variant::fromDVec3(*value);
    }
    if (const haylen::math::Quat* value = lua::Userdata::test<haylen::math::Quat>(L, index)) {
        return haylen::core::Variant::fromQuat(*value);
    }
    if (const haylen::math::Color* value = lua::Userdata::test<haylen::math::Color>(L, index)) {
        return haylen::core::Variant::fromColor(*value);
    }

    throw std::runtime_error(std::format("A value holds nil, booleans, numbers, strings, vectors, rotations, colors and tables of them, not a {}.", luaL_typename(L, index)));
}

// An empty table is an empty list, the table with the keys 1 to its length is a list, and a table whose keys are all strings is a map.
haylen::core::Variant VariantConverter::readTable(lua_State* L, int index, int depth) {
    if (depth >= kMaxDepth) {
        throw std::runtime_error(std::format("A value holds tables at most {} levels deep, and a table that holds itself goes deeper.", kMaxDepth));
    }

    if (isSequence(L, index)) {
        return readList(L, index, depth);
    }

    return readMap(L, index, depth);
}

haylen::core::Variant VariantConverter::readList(lua_State* L, int index, int depth) {
    const auto length = static_cast<std::size_t>(lua_rawlen(L, index));
    std::vector<haylen::core::Variant> items;
    items.reserve(length);
    luaL_checkstack(L, 1, "The list is too deep to read.");
    for (std::size_t position = 1; position <= length; ++position) {
        lua_rawgeti(L, index, static_cast<lua_Integer>(position));
        items.push_back(readValue(L, lua_gettop(L), depth + 1));
        lua_pop(L, 1);
    }

    return haylen::core::Variant::fromList(std::move(items));
}

haylen::core::Variant VariantConverter::readMap(lua_State* L, int index, int depth) {
    std::vector<std::pair<std::string, haylen::core::Variant>> entries;
    luaL_checkstack(L, 2, "The map is too deep to read.");
    lua_pushnil(L);
    while (lua_next(L, index) != 0) {
        if (lua_type(L, -2) != LUA_TSTRING) {
            throw std::runtime_error("A table that a value holds is a list with the keys 1 to its length or a map with string keys, not a mix of both.");
        }

        std::string key = lua::Stack::read<std::string>(L, -2);
        entries.emplace_back(std::move(key), readValue(L, lua_gettop(L), depth + 1));
        lua_pop(L, 1);
    }

    return haylen::core::Variant::fromMap(std::move(entries));
}

// A table is a sequence when it holds exactly as many keys as its length, all of them within it, since the length of a table with holes may stop before its last key.
bool VariantConverter::isSequence(lua_State* L, int index) {
    const auto length = static_cast<lua_Integer>(lua_rawlen(L, index));
    lua_Integer keys = 0;
    luaL_checkstack(L, 2, "The table is too deep to read.");
    lua_pushnil(L);
    while (lua_next(L, index) != 0) {
        lua_pop(L, 1);
        const lua_Integer key = lua_isinteger(L, -1) != 0 ? lua_tointeger(L, -1) : 0;
        if (key < 1 || key > length) {
            lua_pop(L, 1);
            return false;
        }

        ++keys;
    }

    return keys == length;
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

// A null object is nil, an object whose binding added a pusher goes through it, an object that scripts can hold is the userdata of its type, and any other object of a registered type is a table of its properties. An object of a type that the registry does not hold is a defect of the engine.
void VariantConverter::pushObject(lua_State* L, const haylen::core::Variant::Object& object) {
    if (object.pointer == nullptr) {
        lua_pushnil(L);
        return;
    }

    const auto found = object.type != nullptr ? objects.find(std::type_index(*object.type)) : objects.end();
    if (found != objects.end()) {
        found->second(L, object.pointer);
        return;
    }

    const haylen::core::TypeRegistry& types = Runtime::getEngine(L).getTypes();
    const haylen::core::TypeDescriptor* type = object.typeId ? &types.at(*object.typeId) : (object.type != nullptr ? types.find(*object.type) : nullptr);
    if (type == nullptr) {
        throw std::logic_error("Haylen hit an internal error: a value refers to an object that Lua cannot show. Please report it.");
    }

    if (RegisteredObjects::canPush(L, *type)) {
        RegisteredObjects::push(L, {.type = type->getId(), .pointer = const_cast<void*>(object.pointer)});
        return;
    }

    pushFields(L, *type, object.pointer);
}

} // namespace haylen::lua
