// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `e8571acf07e933c4ca6b02efc15bc4125cfdad5cbcd8a4f3a3746a08f336e7ae`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/debug/MonitorClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::debug {

// The client of the interface `haylen.debug.Monitor` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A value that the statistics sample once per frame and show with a graph of its recent history, such as the number of enemies or the size of a queue.
class MonitorClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.debug.Monitor";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"sample", &sample},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int sample(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::MonitorClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.sample();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::debug
