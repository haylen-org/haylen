// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `a20f36267be0afe100a54e64d89272d1a092c16014e78448b934a5a642f60684`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/input/DeviceClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::input {

// The client of the interface `haylen.input.Device` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A device that a plugin adds, which receives what the app sends it.
class DeviceClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.input.Device";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"rumble", &rumble},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int rumble(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::DeviceClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto low = haylen::lua::Stack::read<float>(L, 2);
            const auto high = haylen::lua::Stack::read<float>(L, 3);
            const auto seconds = haylen::lua::Stack::read<float>(L, 4);
            client.rumble(low, high, seconds);
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::input
