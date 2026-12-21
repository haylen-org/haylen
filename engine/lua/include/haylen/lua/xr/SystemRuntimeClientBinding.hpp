// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `f5821ec37606efde7f6193a5fadb0f36073089097e45804e518fa43840a6453d`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/xr/SystemRuntimeClient.hpp"

namespace haylen::lua::xr {

// The client of the service `haylen.xr.SystemRuntime` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The runtime of XR of the platform, such as WebXR of a browser, which the runtime of the platform provides and the XR plugin adds to `Runtimes` after the runtime `inline` of every engine.
class SystemRuntimeClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.xr.SystemRuntime";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"getRuntime", &getRuntime},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getRuntime(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::SystemRuntimeClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getRuntime();
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.xr.Runtime");
            return 1;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::xr
