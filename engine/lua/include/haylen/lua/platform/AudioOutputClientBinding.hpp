// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `6d378f944bd770d70cc4068d7f4ee136842a9e6a80da1844c7fa39f876aff38e`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/AudioMixClient.hpp"
#include "haylen/platform/AudioOutputClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.AudioOutput` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The audio output of a platform, which plays what the mixer of each app mixes. A runtime provides it where the audio library of the engine knows no output of the system, such as the page of a browser or the output of a port, and the mixer of a port without it keeps time without sound, as a device that nobody hears would play.
class AudioOutputClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.AudioOutput";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"open", &open},
            {"getRouteChannels", &getRouteChannels},
            {"getRouteChanges", &getRouteChanges},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int open(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::AudioOutputClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto request = readPlatformAudioOutputRequest(L, 2);
            const auto mix = readPlatformAudioMixObject(L, 3);
            const auto result = client.open(request, mix);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.platform.AudioPlayback");
            return 1;
        });
        // clang-format on
    }

    static int getRouteChannels(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::AudioOutputClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getRouteChannels();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getRouteChanges(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::AudioOutputClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getRouteChanges();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::platform::AudioMixClient readPlatformAudioMixObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.platform.AudioMix", object)) {
            return haylen::platform::AudioMixClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.platform.AudioMix", false);
        return haylen::platform::AudioMixClient();
    }

    [[nodiscard]] static haylen::platform::AudioOutputClient::Request readPlatformAudioOutputRequest(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::AudioOutputClient::Request result;
        lua_getfield(L, table, "sampleRate");
        if (!lua_isnil(L, -1)) {
            result.sampleRate = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "channels");
        if (!lua_isnil(L, -1)) {
            result.channels = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "latency");
        if (!lua_isnil(L, -1)) {
            result.latency = haylen::lua::Stack::read<haylen::platform::AudioOutputClient::Latency>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::platform
