#include "haylen/lua/RegisteredObjects.hpp"

#include "haylen/lua/TypeObjects.hpp"

namespace haylen::lua {

std::optional<RegisteredObjects::Object> RegisteredObjects::find(lua_State* L, int index) {
    if (const std::optional<TypeObjects::Object> object = TypeObjects::test(L, index)) {
        // The plugin that made the object owns it, and its type tells whether it is still usable at each access.
        return Object{.type = object->type, .pointer = std::shared_ptr<void>(std::shared_ptr<void>{}, object->pointer)};
    }

    const Access* access = kUserdata.find(L, index);
    return access != nullptr ? std::optional(access->find(L, lua_absindex(L, index))) : std::nullopt;
}

std::optional<HaylenInstance> RegisteredObjects::read(lua_State* L, int index) {
    if (const std::optional<TypeObjects::Object> object = TypeObjects::test(L, index)) {
        return HaylenInstance{.type = object->type->getId(), .pointer = object->pointer};
    }

    const Access* access = kUserdata.find(L, index);
    return access != nullptr ? std::optional(access->read(L, lua_absindex(L, index))) : std::nullopt;
}

void RegisteredObjects::push(lua_State* L, HaylenInstance instance) {
    if (instance.pointer == nullptr) {
        lua_pushnil(L);
        return;
    }

    const haylen::core::TypeDescriptor& type = Runtime::getEngine(L).getTypes().at(instance.type);
    if (const Access* access = findType(L, type)) {
        access->push(L, instance.pointer);
        return;
    }

    TypeObjects::push(L, type, instance.pointer);
}

bool RegisteredObjects::canPush(lua_State* L, const haylen::core::TypeDescriptor& type) {
    return type.checksValidity() || findType(L, type) != nullptr;
}

void RegisteredObjects::addType(lua_State* L, const std::type_info& type, const Access& access) {
    luaL_getsubtable(L, LUA_REGISTRYINDEX, kTypes);
    lua_pushlightuserdata(L, const_cast<Access*>(&access));
    lua_setfield(L, -2, type.name());
    lua_pop(L, 1);
}

const RegisteredObjects::Access* RegisteredObjects::findType(lua_State* L, const haylen::core::TypeDescriptor& type) {
    if (type.getType() == nullptr) {
        return nullptr;
    }

    luaL_getsubtable(L, LUA_REGISTRYINDEX, kTypes);
    lua_getfield(L, -1, type.getType()->name());
    const auto* access = static_cast<const Access*>(lua_touserdata(L, -1));
    lua_pop(L, 2);
    return access;
}

} // namespace haylen::lua
