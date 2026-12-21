// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `e316b4751359c956b52bd2dd2721d64d6b5b2958556c75ad9f7a09aee80b16b1`.
#pragma once

#include <lua.hpp>

#include <exception>
#include <string_view>

#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/SafeAreaProvider.hpp"

namespace haylen::lua::platform {

// The provider of `haylen.platform.SafeArea` that the Lua part of a plugin gives through the table that its plugin file provides under the name of the service, calling the method of the table with the name of each function. The safe area of the window, which the interface of the app keeps inside: the safe area of the screen around the app, or of its simulation, widened on each edge by what the native views of plugins reserve there, and the whole window while the app has no window to show. The engine provides it for every platform.
class ScriptedSafeArea final : public haylen::platform::SafeAreaProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedSafeArea() noexcept : ScriptedProvider(kService) {}

    static constexpr std::string_view kService = "haylen.platform.SafeArea";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] haylen::platform::EdgeInsets getInsets() noexcept override {
        haylen::platform::EdgeInsets result{};
        try {
            // clang-format off
            runMethod("getInsets", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = readEdgeInsets(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

  private:
    [[nodiscard]] static haylen::platform::EdgeInsets readEdgeInsets(lua_State* L, int index) {
        haylen::platform::EdgeInsets result;
        lua_getfield(L, index, "left");
        if (!lua_isnil(L, -1)) {
            result.left = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, index, "top");
        if (!lua_isnil(L, -1)) {
            result.top = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, index, "right");
        if (!lua_isnil(L, -1)) {
            result.right = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, index, "bottom");
        if (!lua_isnil(L, -1)) {
            result.bottom = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::platform
