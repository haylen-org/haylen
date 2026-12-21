// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `002a7cee55cc3e0084a3bbd28cbc85a58b94ea69b699042237b2f8eef6f5e0cf`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/BackgroundTaskClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The client of the interface `haylen.core.BackgroundTask` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A task that the system runs the app for in the background, which the plugin that scheduled it starts, and which tells the system how the app finished it.
class BackgroundTaskClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.core.BackgroundTask";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"finish", &finish},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int finish(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::BackgroundTaskClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto succeeded = haylen::lua::Stack::read<bool>(L, 2);
            client.finish(succeeded);
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::core
