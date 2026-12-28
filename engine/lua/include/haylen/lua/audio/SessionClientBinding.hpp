// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `8416135537da4f1eb983017968974e81f8cf21682a2c7487f6c0f8bf2ff198d1`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/audio/SessionClient.hpp"
#include "haylen/core/ContractStruct.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/Answer.hpp"
#include "haylen/platform/AnswerRequirement.hpp"
#include "haylen/platform/AudioSessionClient.hpp"

namespace haylen::lua::audio {

// The client of the service `haylen.audio.Session` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The audio session of the app, which combines the requests of its owners into the one session of the system that `haylen.platform.AudioSession` applies: the session of `haylen.json` while a voice that holds the session plays and the requests of scripts and plugins, such as a plugin whose player of the platform plays a video or a call. Recording wins over playing alone, the voice mode holds while any request asks for it, the strongest category wins, the sound of other apps plays along only while every request accepts it, and the mixer yields to the strongest yield of the requests, so a plugin whose player holds the audio focus of the system lowers or pauses the mixer of the app instead of the mixer taking the focus back. While an interruption holds the sound, the request of the app stays as it was when it began.
class SessionClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.audio.Session";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 6> methods{{
            {"addRequest", &addRequest},
            {"removeRequest", &removeRequest},
            {"getState", &getState},
            {"getYield", &getYield},
            {"endInterruption", &endInterruption},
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

    static int endInterruption(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::SessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto answer = haylen::lua::ContractValues::readCallback(L, 2, &pushCPlatformAnswer, storage);
            storage.handCallbacks();
            client.endInterruption(answer);
            return 0;
        });
        // clang-format on
    }

    static void pushCPlatformAnswer(lua_State* L, const void* value) {
        pushPlatformAnswer(L, haylen::core::ContractStruct::read<haylen::platform::Answer>(value));
    }

    static void pushPlatformAnswer(lua_State* L, const haylen::platform::Answer& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.state);
        lua_setfield(L, -2, "state");
        pushPlatformAnswerRequirementList(L, value.missing);
        lua_setfield(L, -2, "missing");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    static void pushPlatformAnswerRequirement(lua_State* L, const haylen::platform::AnswerRequirement& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.file);
        lua_setfield(L, -2, "file");
        haylen::lua::Stack::push(L, value.snippet);
        lua_setfield(L, -2, "snippet");
    }

    static void pushPlatformAnswerRequirementList(lua_State* L, std::span<const HaylenPlatformAnswerRequirement> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushPlatformAnswerRequirement(L, haylen::platform::AnswerRequirement::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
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
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::audio::SessionClient::Request result;
        haylen::lua::ContractValues::readField(L, table, "category", [&] { result.category = haylen::lua::Stack::read<haylen::platform::AudioSessionClient::Category>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "mixWithOthers", [&] { result.mixWithOthers = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "record", [&] { result.record = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "voice", [&] { result.voice = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "yield", [&] { result.yield = haylen::lua::Stack::read<haylen::audio::SessionClient::Yield>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::audio
