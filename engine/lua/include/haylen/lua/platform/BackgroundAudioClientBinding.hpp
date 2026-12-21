// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `7b91dd0e47a4363c86cc9e63a1d9a930bd4acc8f171e2e0dbc8f187991782d82`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/BackgroundAudioClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.BackgroundAudio` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The audio of an app in the background, on a platform that halts apps in the background unless they declare to the system that they play audio there, such as iOS and Android. The runtime of such a platform runs the frames of an app that plays there, so the mixer keeps its streams full.
class BackgroundAudioClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.BackgroundAudio";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"isDeclared", &isDeclared},
            {"setEnabled", &setEnabled},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int isDeclared(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::BackgroundAudioClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isDeclared();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setEnabled(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::BackgroundAudioClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto value = haylen::lua::Stack::read<bool>(L, 2);
            client.setEnabled(value);
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::platform
