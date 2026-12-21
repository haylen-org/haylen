// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `5dbd17987c8419602c7e857ddd95965e172ffc53a5f3eae2b991ecb77179a395`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/AudioRouteClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.AudioRoute` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The route of the system audio output: the speakers it plays, on a platform whose audio session opens fewer channels than the route has unless an app asks for them, such as iOS, iPadOS, tvOS and visionOS, and whether headphones play it, which binaural voices follow. The mixer asks for the channels of its layout, or for every channel of the route when its layout follows the output, before it opens the output, opens the output again when a change of the route leaves it with other speakers, and asks for the headphones when it starts, when the app becomes active and whenever the route changes.
class AudioRouteClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.AudioRoute";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 5> methods{{
            {"getChannels", &getChannels},
            {"request", &request},
            {"getChanges", &getChanges},
            {"getHeadphones", &getHeadphones},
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

    static int getChanges(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::AudioRouteClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getChanges();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getHeadphones(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::AudioRouteClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getHeadphones();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::platform
