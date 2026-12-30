#include "haylen/lua/ClassTable.hpp"

#include <format>
#include <stdexcept>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/MissingMember.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua {

ClassTable::ClassTable(lua_State* L, const char* name) : state(L), typeName(name) {
    Userdata::newMetatable(L, name);
    metatable = lua_gettop(L);
    lua_newtable(L);
    methods = lua_gettop(L);
    lua_newtable(L);
    getters = lua_gettop(L);
    lua_newtable(L);
    setters = lua_gettop(L);
}

void ClassTable::requireNewName(const char* name) {
    const int top = lua_gettop(state);
    const bool taken = lua_getfield(state, methods, name) != LUA_TNIL || lua_getfield(state, getters, name) != LUA_TNIL;
    lua_settop(state, top);
    if (taken) {
        lua_settop(state, metatable - 1);
        throw std::logic_error(std::format("The type \"{}\" has two members with the name \"{}\". Give each member a name of its own.", typeName, name));
    }
}

void ClassTable::addFunction(const char* name, lua_CFunction callable) {
    requireNewName(name);
    lua_pushcfunction(state, callable);
    lua_setfield(state, methods, name);
}

void ClassTable::addProperty(const char* name, lua_CFunction getter, lua_CFunction setter) {
    requireNewName(name);
    lua_pushcfunction(state, getter);
    lua_setfield(state, getters, name);

    if (setter != nullptr) {
        lua_pushcfunction(state, setter);
        lua_setfield(state, setters, name);
    }
}

void ClassTable::addMeta(const char* name, lua_CFunction callable) {
    lua_pushcfunction(state, callable);
    lua_setfield(state, metatable, name);
}

void ClassTable::setIndexer(lua_CFunction getter, lua_CFunction setter) noexcept {
    indexGetter = getter;
    indexSetter = setter;
}

void ClassTable::setNamed(lua_CFunction getter, lua_CFunction setter) noexcept {
    nameGetter = getter;
    nameSetter = setter;
}

void ClassTable::finish() {
    lua_pushvalue(state, getters);
    lua_setfield(state, metatable, "__properties");
    lua_pushvalue(state, setters);
    lua_setfield(state, metatable, "__writable");

    lua_pushvalue(state, methods);
    lua_pushvalue(state, getters);
    lua_pushstring(state, typeName);
    if (indexGetter != nullptr) {
        lua_pushcfunction(state, indexGetter);
        lua_pushcclosure(state, &indexWithIntegers, 4);
    } else if (nameGetter != nullptr) {
        lua_pushcfunction(state, nameGetter);
        lua_pushcclosure(state, &indexWithNames, 4);
    } else {
        lua_pushcclosure(state, &index, 3);
    }

    lua_setfield(state, metatable, "__index");

    lua_pushvalue(state, setters);
    lua_pushstring(state, typeName);
    if (indexSetter != nullptr) {
        lua_pushcfunction(state, indexSetter);
        lua_pushcclosure(state, &newIndexWithIntegers, 3);
    } else if (nameSetter != nullptr) {
        lua_pushcfunction(state, nameSetter);
        lua_pushcclosure(state, &newIndexWithNames, 3);
    } else {
        lua_pushcclosure(state, &newIndex, 2);
    }

    lua_setfield(state, metatable, "__newindex");
    lua_settop(state, metatable - 1);
}

int ClassTable::refuseMember(lua_State* L) {
    MissingMember::raise(L, std::format("The type \"{}\" has no member", lua_tostring(L, lua_upvalueindex(kReadName))), 2, {lua_upvalueindex(kMethods), lua_upvalueindex(kGetters)});
}

int ClassTable::refuseProperty(lua_State* L) {
    MissingMember::raise(L, std::format("The type \"{}\" has no writable property", lua_tostring(L, lua_upvalueindex(kWriteName))), 2, {lua_upvalueindex(kSetters)});
}

bool ClassTable::findMember(lua_State* L, int& results) {
    lua_pushvalue(L, 2);
    if (lua_rawget(L, lua_upvalueindex(kMethods)) != LUA_TNIL) {
        results = 1;
        return true;
    }

    lua_pop(L, 1);
    lua_pushvalue(L, 2);
    const bool found = lua_rawget(L, lua_upvalueindex(kGetters)) == LUA_TFUNCTION;
    const lua_CFunction getter = found ? lua_tocfunction(L, -1) : nullptr;
    lua_pop(L, 1);
    if (found) {
        results = getter(L);
    }

    return found;
}

int ClassTable::index(lua_State* L) {
    int results = 0;
    return findMember(L, results) ? results : Binding::native<&refuseMember>(L);
}

int ClassTable::indexWithIntegers(lua_State* L) {
    return lua_type(L, 2) == LUA_TNUMBER ? lua_tocfunction(L, lua_upvalueindex(kReadOther))(L) : index(L);
}

int ClassTable::indexWithNames(lua_State* L) {
    int results = 0;
    return findMember(L, results) ? results : lua_tocfunction(L, lua_upvalueindex(kReadOther))(L);
}

bool ClassTable::writeProperty(lua_State* L, int& results) {
    lua_pushvalue(L, 2);
    const bool found = lua_rawget(L, lua_upvalueindex(kSetters)) == LUA_TFUNCTION;
    const lua_CFunction setter = found ? lua_tocfunction(L, -1) : nullptr;
    lua_pop(L, 1);
    if (found) {
        results = setter(L);
    }

    return found;
}

int ClassTable::newIndex(lua_State* L) {
    int results = 0;
    return writeProperty(L, results) ? results : Binding::native<&refuseProperty>(L);
}

int ClassTable::newIndexWithIntegers(lua_State* L) {
    return lua_type(L, 2) == LUA_TNUMBER ? lua_tocfunction(L, lua_upvalueindex(kWriteOther))(L) : newIndex(L);
}

int ClassTable::newIndexWithNames(lua_State* L) {
    int results = 0;
    return writeProperty(L, results) ? results : lua_tocfunction(L, lua_upvalueindex(kWriteOther))(L);
}

} // namespace haylen::lua
