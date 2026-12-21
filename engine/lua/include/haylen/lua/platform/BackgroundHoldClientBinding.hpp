// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `bf1ed0874f8730d333eb477270810e9bf2bf1f7e1331dc9c9ed48891a01fa755`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/BackgroundHoldClient.hpp"

namespace haylen::lua::platform {

// The client of the interface `haylen.platform.BackgroundHold` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. One hold of the time in the background, which lasts until its owner ends or it is released.
class BackgroundHoldClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.BackgroundHold";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::BackgroundHoldClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::platform
