// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `61315e6553526f6bd4ea0979c999837462165592e32f527eab60f8a0fae58f21`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/TurnScreenClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.TurnScreen` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The screen that asks the person to turn the device, on a platform whose system may turn and resize the window of an app with the device and the person, whatever orientations the app takes, as iPadOS always does and Android does on large screens. While the system leaves the shape of the window free, the engine fits the design of an app of one orientation into a window of the other shape, and covers the window with this screen while such a window fills its screen, where only turning the device gives the app its shape.
class TurnScreenClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.TurnScreen";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 5> methods{{
            {"isWindowShapeFree", &isWindowShapeFree},
            {"isWindowFillingScreen", &isWindowFillingScreen},
            {"show", &show},
            {"hide", &hide},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int isWindowShapeFree(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::TurnScreenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isWindowShapeFree();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int isWindowFillingScreen(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::TurnScreenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isWindowFillingScreen();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int show(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::TurnScreenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto request = readPlatformTurnScreenRequest(L, 2);
            client.show(request);
            return 0;
        });
        // clang-format on
    }

    static int hide(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::TurnScreenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.hide();
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::platform::TurnScreenClient::Request readPlatformTurnScreenRequest(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::TurnScreenClient::Request result;
        lua_getfield(L, table, "orientation");
        if (!lua_isnil(L, -1)) {
            result.orientation = haylen::lua::Stack::read<haylen::platform::TurnScreenClient::Orientation>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "background");
        if (!lua_isnil(L, -1)) {
            result.background = haylen::lua::Stack::read<haylen::math::Color>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "darkBackground");
        if (!lua_isnil(L, -1)) {
            result.darkBackground = haylen::lua::Stack::read<haylen::math::Color>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::platform
