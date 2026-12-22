// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `dccc322e60e83d430acfb8cfc3f2cc26cf3a8235bf7ce23b80ca92e366b4e783`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/audio/SessionClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/AudioSessionClient.hpp"

namespace haylen::lua::audio {

// The client of the service `haylen.audio.Session` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The audio session of the app, which combines the requests of its owners into the one session of the system that `haylen.platform.AudioSession` applies: the session of `haylen.json` while a voice that holds the session plays and the requests of scripts and plugins, such as a plugin whose player of the platform plays a video or a call. Recording wins over playing alone, the voice mode holds while any request asks for it, the strongest category wins, the sound of other apps plays along only while every request accepts it, and the mixer yields to the strongest yield of the requests, so a plugin whose player holds the audio focus of the system lowers or pauses the mixer of the app instead of the mixer taking the focus back.
class SessionClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.audio.Session";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 5> methods{{
            {"addRequest", &addRequest},
            {"removeRequest", &removeRequest},
            {"getState", &getState},
            {"getYield", &getYield},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int addRequest(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto request = readAudioSessionRequest(L, 2);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            const auto result = client.addRequest(request, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int removeRequest(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto request = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.removeRequest(request);
            return 0;
        });
        // clang-format on
    }

    static int getState(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getState();
            pushPlatformAudioSessionState(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getYield(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getYield();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushPlatformAudioSessionState(lua_State* L, const haylen::platform::AudioSessionClient::State& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.active);
        lua_setfield(L, -2, "active");
        haylen::lua::Stack::push(L, value.category);
        lua_setfield(L, -2, "category");
        haylen::lua::Stack::push(L, value.record);
        lua_setfield(L, -2, "record");
        haylen::lua::Stack::push(L, value.voice);
        lua_setfield(L, -2, "voice");
        haylen::lua::Stack::push(L, value.mixWithOthers);
        lua_setfield(L, -2, "mixWithOthers");
    }

    [[nodiscard]] static haylen::audio::SessionClient::Request readAudioSessionRequest(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::audio::SessionClient::Request result;
        lua_getfield(L, table, "category");
        if (!lua_isnil(L, -1)) {
            result.category = haylen::lua::Stack::read<haylen::platform::AudioSessionClient::Category>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "mixWithOthers");
        if (!lua_isnil(L, -1)) {
            result.mixWithOthers = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "record");
        if (!lua_isnil(L, -1)) {
            result.record = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "voice");
        if (!lua_isnil(L, -1)) {
            result.voice = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "yield");
        if (!lua_isnil(L, -1)) {
            result.yield = haylen::lua::Stack::read<haylen::audio::SessionClient::Yield>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::audio
