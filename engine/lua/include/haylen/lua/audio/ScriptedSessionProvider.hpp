// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `35cb9be474f34be9a996288129e3f0edd40b61e8bc84bba5601348d5f159bdb2`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string_view>

#include "haylen/audio/SessionClient.hpp"
#include "haylen/audio/SessionProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/AudioSessionClient.hpp"

namespace haylen::lua::audio {

// The provider of the service `haylen.audio.Session` that a Lua table gives, calling the method of the table with the name of each function. The audio session of the app, which combines the requests of its owners into the one session of the system that `haylen.platform.AudioSession` applies: the session of `haylen.json` while a voice that holds the session plays and the requests of scripts and plugins, such as a plugin whose player of the platform plays a video or a call. Recording wins over playing alone, the voice mode holds while any request asks for it, the strongest category wins, the sound of other apps plays along only while every request accepts it, and the mixer yields to the strongest yield of the requests, so a plugin whose player holds the audio focus of the system lowers or pauses the mixer of the app instead of the mixer taking the focus back.
class ScriptedSessionProvider final : public haylen::audio::SessionProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedSessionProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.audio.Session";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenHandle addRequest(const haylen::audio::SessionClient::Request& request, HaylenOwner owner) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("addRequest", [&](lua_State* L) {
            pushAudioSessionRequest(L, request);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void removeRequest(HaylenHandle request) override {
        // clang-format off
        runMethod("removeRequest", [&](lua_State* L) {
            haylen::lua::Stack::push(L, request);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::platform::AudioSessionClient::State getState() noexcept override {
        haylen::platform::AudioSessionClient::State result{};
        try {
            // clang-format off
            runMethod("getState", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = readPlatformAudioSessionState(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] haylen::audio::SessionClient::Yield getYield() noexcept override {
        haylen::audio::SessionClient::Yield result{};
        try {
            // clang-format off
            runMethod("getYield", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<haylen::audio::SessionClient::Yield>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

  private:
    static void pushAudioSessionRequest(lua_State* L, const haylen::audio::SessionClient::Request& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.category);
        lua_setfield(L, -2, "category");
        haylen::lua::Stack::push(L, value.mixWithOthers);
        lua_setfield(L, -2, "mixWithOthers");
        haylen::lua::Stack::push(L, value.record);
        lua_setfield(L, -2, "record");
        haylen::lua::Stack::push(L, value.voice);
        lua_setfield(L, -2, "voice");
        haylen::lua::Stack::push(L, value.yield);
        lua_setfield(L, -2, "yield");
    }

    [[nodiscard]] static haylen::platform::AudioSessionClient::State readPlatformAudioSessionState(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::AudioSessionClient::State result;
        lua_getfield(L, table, "active");
        if (!lua_isnil(L, -1)) {
            result.active = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "category");
        if (!lua_isnil(L, -1)) {
            result.category = haylen::lua::Stack::read<haylen::platform::AudioSessionClient::Category>(L, -1);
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
        lua_getfield(L, table, "mixWithOthers");
        if (!lua_isnil(L, -1)) {
            result.mixWithOthers = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::audio
