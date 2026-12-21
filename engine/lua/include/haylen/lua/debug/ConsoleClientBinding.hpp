// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `040ca18d30dd65805ab529cb88bb333a8837098df26ca567f9a14970f59317e5`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/debug/ConsoleClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::debug {

// The client of the service `haylen.debug.Console` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The developer console, which runs the commands of the engine, the plugins and the app from a line of text, such as `gold 50` or `say "Hello there"`, for the terminal of the development server, the web page and the app.
class ConsoleClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.debug.Console";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"run", &run},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int run(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::ConsoleClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto line = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.run(line);
            pushDebugConsoleResult(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushDebugConsoleResult(lua_State* L, const haylen::debug::ConsoleClient::Result& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.ok);
        lua_setfield(L, -2, "ok");
        haylen::lua::Stack::push(L, value.output);
        lua_setfield(L, -2, "output");
    }
};

} // namespace haylen::lua::debug
