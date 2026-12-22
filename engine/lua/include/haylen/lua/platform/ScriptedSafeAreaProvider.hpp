// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `558470eeb0cf9aa2453c81122af168da096cdf507fda98f2216461fb8b7ada66`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/EdgeInsets.hpp"
#include "haylen/platform/SafeAreaProvider.hpp"

namespace haylen::lua::platform {

// The provider of the service `haylen.platform.SafeArea` that a Lua table gives, calling the method of the table with the name of each function. The safe area of the window, which the interface of the app keeps inside: the safe area of the screen around the app, or of its simulation, widened on each edge by what the native views of plugins reserve there, and the whole window while the app has no window to show. The engine provides it for every platform.
class ScriptedSafeAreaProvider final : public haylen::platform::SafeAreaProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedSafeAreaProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.SafeArea";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] haylen::platform::EdgeInsets getInsets() noexcept override {
        haylen::platform::EdgeInsets result{};
        try {
            // clang-format off
            runMethod("getInsets", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = readPlatformEdgeInsets(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

  private:
    [[nodiscard]] static haylen::platform::EdgeInsets readPlatformEdgeInsets(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::EdgeInsets result;
        lua_getfield(L, table, "left");
        if (!lua_isnil(L, -1)) {
            result.left = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "top");
        if (!lua_isnil(L, -1)) {
            result.top = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "right");
        if (!lua_isnil(L, -1)) {
            result.right = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "bottom");
        if (!lua_isnil(L, -1)) {
            result.bottom = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::platform
