#include "animation/BoneWeights.hpp"

#include <lua.hpp>

#include <stdexcept>

#include "haylen/lua/Stack.hpp"

namespace haylen::lua::animation {

std::map<std::string, float, std::less<>> BoneWeights::read(lua_State* L, int index) {
    if (!lua_istable(L, index)) {
        throw std::invalid_argument(kError);
    }

    const int table = lua_absindex(L, index);
    std::map<std::string, float, std::less<>> weights;
    lua_pushnil(L);
    while (lua_next(L, table) != 0) {
        if (lua_type(L, -2) != LUA_TSTRING || lua_type(L, -1) != LUA_TNUMBER) {
            throw std::invalid_argument(kError);
        }

        weights.emplace(lua::Stack::read<std::string>(L, -2), lua::Stack::read<float>(L, -1));
        lua_pop(L, 1);
    }

    return weights;
}

} // namespace haylen::lua::animation
