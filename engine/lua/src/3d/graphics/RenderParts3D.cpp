#include "haylen/lua/3d/RenderParts3D.hpp"

#include <new>

namespace haylen::lua {

std::shared_ptr<haylen::graphics3d::RenderWorld3D::Part> RenderParts3D::test(lua_State* L, int index) {
    if (lua_type(L, index) != LUA_TUSERDATA) {
        return nullptr;
    }

    const int value = lua_absindex(L, index);
    std::shared_ptr<haylen::graphics3d::RenderWorld3D::Part> part;
    pushRegistry(L);
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, -1));
    for (lua_Integer entry = 1; entry <= count && !part; ++entry) {
        lua_rawgeti(L, -1, entry);
        const auto* functions = static_cast<const Functions*>(lua_touserdata(L, -1));
        lua_pop(L, 1);
        part = functions->test(L, value);
    }

    lua_pop(L, 1);
    return part;
}

bool RenderParts3D::push(lua_State* L, const std::shared_ptr<haylen::graphics3d::RenderWorld3D::Part>& part) {
    if (!part) {
        return false;
    }

    const haylen::graphics3d::RenderWorld3D::Part& shown = *part;
    pushRegistry(L);
    lua_getfield(L, -1, typeid(shown).name());
    const auto* functions = static_cast<const Functions*>(lua_touserdata(L, -1));
    lua_pop(L, 2);
    if (functions == nullptr) {
        return false;
    }

    functions->push(L, part);
    return true;
}

// The functions live in a userdata without a finalizer, since they are plain pointers, which both keys of the class share.
void RenderParts3D::add(lua_State* L, const std::type_info& part, Functions functions) {
    pushRegistry(L);
    new (lua_newuserdatauv(L, sizeof(Functions), 0)) Functions{functions};
    lua_pushvalue(L, -1);
    lua_rawseti(L, -3, static_cast<lua_Integer>(lua_rawlen(L, -3)) + 1);
    lua_setfield(L, -2, part.name());
    lua_pop(L, 1);
}

void RenderParts3D::pushRegistry(lua_State* L) {
    if (lua_getfield(L, LUA_REGISTRYINDEX, kRegistryKey) == LUA_TTABLE) {
        return;
    }

    lua_pop(L, 1);
    lua_newtable(L);
    lua_pushvalue(L, -1);
    lua_setfield(L, LUA_REGISTRYINDEX, kRegistryKey);
}

} // namespace haylen::lua
