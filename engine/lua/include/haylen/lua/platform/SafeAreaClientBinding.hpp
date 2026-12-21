// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `690c4a6a42f62a686b904aba95c03d5b1488bd0e110c6fc056b596ea051bc1cd`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/EdgeInsets.hpp"
#include "haylen/platform/SafeAreaClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.SafeArea` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The safe area of the window, which the interface of the app keeps inside: the safe area of the screen around the app, or of its simulation, widened on each edge by what the native views of plugins reserve there, and the whole window while the app has no window to show. The engine provides it for every platform.
class SafeAreaClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.SafeArea";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"getInsets", &getInsets},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getInsets(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SafeAreaClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getInsets();
            pushPlatformEdgeInsets(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushPlatformEdgeInsets(lua_State* L, const haylen::platform::EdgeInsets& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.left);
        lua_setfield(L, -2, "left");
        haylen::lua::Stack::push(L, value.top);
        lua_setfield(L, -2, "top");
        haylen::lua::Stack::push(L, value.right);
        lua_setfield(L, -2, "right");
        haylen::lua::Stack::push(L, value.bottom);
        lua_setfield(L, -2, "bottom");
    }
};

} // namespace haylen::lua::platform
