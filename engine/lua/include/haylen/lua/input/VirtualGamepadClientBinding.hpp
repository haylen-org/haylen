// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `49141574ae19ce0e8d25e747cc614839c178d3d4ca1efa7165215e437bd49147`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/input/VirtualGamepadClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::input {

// The client of the interface `haylen.input.VirtualGamepad` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A virtual gamepad that a plugin adds, which receives the rumbles that the app sends it.
class VirtualGamepadClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.input.VirtualGamepad";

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
            const haylen::input::VirtualGamepadClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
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
