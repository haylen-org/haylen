// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `052d52b23e68ecdeb67045b8fe2d3f020c98bd0c9e268857698aa684249111ec`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/input/DeviceClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/Rumble.hpp"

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
