// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `94899530e4b67575dcd2c272de90a83b67ca0900c32877c16a9e413ca72a4fa4`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/debug/ConsoleCommandClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::debug {

// The client of the interface `haylen.debug.ConsoleCommand` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The handler of a command of the developer console.
class ConsoleCommandClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.debug.ConsoleCommand";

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
            const haylen::debug::ConsoleCommandClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto arguments = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.run(arguments);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::debug
