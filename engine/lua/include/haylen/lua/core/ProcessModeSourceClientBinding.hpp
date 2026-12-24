// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `8e55e4a8deec8efd33b40fff0dadbe7c3cf98ebedb740de9969609245ee8d5f2`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/ProcessModeSourceClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The client of the interface `haylen.core.ProcessModeSource` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The process mode that a timer or a tween of the mode `inherit` follows, such as the mode of the scene that owns it, which can change while the timer or the tween lives.
class ProcessModeSourceClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.core.ProcessModeSource";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"getProcessMode", &getProcessMode},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getProcessMode(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::ProcessModeSourceClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getProcessMode();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::ProcessModeSourceClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            haylen::lua::ContractValues::endObject(L, 1);
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::core
