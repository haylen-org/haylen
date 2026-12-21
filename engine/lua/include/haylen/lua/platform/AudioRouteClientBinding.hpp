// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `6aecda671bc7628ac40c72da1611334a0c76d809309d6439aac5430142fbad88`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/AudioRouteClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.AudioRoute` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The speakers of the route of the system audio output, on a platform whose audio session opens fewer channels than the route has unless an app asks for them, such as iOS, iPadOS, tvOS and visionOS. The mixer asks for the channels of its layout, or for every channel of the route when its layout follows the output, before it opens the output, and opens the output again when a change of the route leaves it with other speakers.
class AudioRouteClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.AudioRoute";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"getChannels", &getChannels},
            {"request", &request},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getChannels(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::AudioRouteClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getChannels();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int request(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::AudioRouteClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto channels = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            client.request(channels);
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::platform
