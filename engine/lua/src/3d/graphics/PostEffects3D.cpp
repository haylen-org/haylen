#include "haylen/lua/3d/PostEffects3D.hpp"

#include <format>
#include <new>
#include <stdexcept>
#include <string>

namespace haylen::lua {

std::shared_ptr<haylen::graphics3d::PostEffect3D> PostEffects3D::check(lua_State* L, int index) {
    const int value = lua_absindex(L, index);
    pushRegistry(L);
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, -1));
    for (lua_Integer entry = 1; entry <= count; ++entry) {
        lua_rawgeti(L, -1, entry);
        const auto* functions = static_cast<const Functions*>(lua_touserdata(L, -1));
        lua_pop(L, 1);
        std::shared_ptr<haylen::graphics3d::PostEffect3D> effect = functions->test(L, value);
        if (effect != nullptr) {
            lua_pop(L, 1);
            return effect;
        }
    }

    lua_pop(L, 1);
    luaL_typeerror(L, value, "an effect of the lens of 3D views");
    return nullptr;
}

haylen::graphics3d::PostSettings3D PostEffects3D::read(lua_State* L, int index, const haylen::graphics3d::PostEffect3D& effect, std::string_view name) {
    const Functions* functions = find(L, typeid(effect));
    if (functions == nullptr) {
        const std::string message = std::format("The effect of the lens \"{}\" takes no settings from Lua, since its plugin gives them no Lua table.", name);
        throw std::runtime_error(message);
    }

    return functions->read(L, lua_absindex(L, index), effect);
}

void PostEffects3D::push(lua_State* L, const haylen::graphics3d::PostSettings3D& settings, std::string_view name) {
    const Functions* functions = find(L, settings.getType());
    if (functions == nullptr) {
        const std::string message = std::format("The settings that the camera gives the effect of the lens \"{}\" have no Lua table, since its plugin gives them none.", name);
        throw std::runtime_error(message);
    }

    functions->push(L, settings);
}

// The functions live in a userdata without a finalizer, since they are plain pointers, which every key of the class shares.
void PostEffects3D::add(lua_State* L, const std::type_info& effect, const std::type_info& settings, Functions functions) {
    pushRegistry(L);
    new (lua_newuserdatauv(L, sizeof(Functions), 0)) Functions{functions};
    lua_pushvalue(L, -1);
    lua_rawseti(L, -3, static_cast<lua_Integer>(lua_rawlen(L, -3)) + 1);
    lua_pushvalue(L, -1);
    lua_setfield(L, -3, effect.name());
    lua_setfield(L, -2, settings.name());
    lua_pop(L, 1);
}

void PostEffects3D::pushRegistry(lua_State* L) {
    if (lua_getfield(L, LUA_REGISTRYINDEX, kRegistryKey) == LUA_TTABLE) {
        return;
    }

    lua_pop(L, 1);
    lua_newtable(L);
    lua_pushvalue(L, -1);
    lua_setfield(L, LUA_REGISTRYINDEX, kRegistryKey);
}

const PostEffects3D::Functions* PostEffects3D::find(lua_State* L, const std::type_info& type) {
    pushRegistry(L);
    lua_getfield(L, -1, type.name());
    const auto* functions = static_cast<const Functions*>(lua_touserdata(L, -1));
    lua_pop(L, 2);
    return functions;
}

} // namespace haylen::lua
