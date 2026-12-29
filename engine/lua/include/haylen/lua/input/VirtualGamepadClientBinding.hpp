// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `987d5037d3611ed905d91eb0fe9f9fe2bd32966a5ffd174f658c2a46d6f06746`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/input/VirtualGamepadClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/Rumble.hpp"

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
            const auto rumble = readPlatformRumble(L, 2);
            client.rumble(rumble);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::platform::Rumble readPlatformRumble(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::Rumble result;
        haylen::lua::ContractValues::readField(L, table, "low", [&] { result.low = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "high", [&] { result.high = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "duration", [&] { result.duration = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::input
