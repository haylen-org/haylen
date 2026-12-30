// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `9925a1e29d8f2b72ee25f07deb1e79cc58eaba84bdeed81bffc2e2c6b0a9382d`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/audio/PlaybackClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::audio {

// The client of the interface `haylen.audio.Playback` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. One opening of the audio output, which the mixer starts and stops and releases when it closes the output. The start and the stop never fail, and a playback that stops working after it opened says why through `getFailure`, which the frame thread asks once per frame.
class PlaybackClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.audio.Playback";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 9> methods{{
            {"getFormat", &getFormat},
            {"start", &start},
            {"stop", &stop},
            {"isLocked", &isLocked},
            {"getFailure", &getFailure},
            {"isInterrupted", &isInterrupted},
            {"canRest", &canRest},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getFormat(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::PlaybackClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getFormat();
            pushAudioPlaybackFormat(L, result);
            return 1;
        });
        // clang-format on
    }

    static int start(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::PlaybackClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.start();
            return 0;
        });
        // clang-format on
    }

    static int stop(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::PlaybackClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.stop();
            return 0;
        });
        // clang-format on
    }

    static int isLocked(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::PlaybackClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isLocked();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getFailure(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::PlaybackClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getFailure();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int isInterrupted(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::PlaybackClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isInterrupted();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int canRest(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::PlaybackClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.canRest();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::PlaybackClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            haylen::lua::ContractValues::endObject(L, 1);
            return 0;
        });
        // clang-format on
    }

    static void pushAudioPlaybackFormat(lua_State* L, const haylen::audio::PlaybackClient::Format& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.sampleRate);
        lua_setfield(L, -2, "sampleRate");
        haylen::lua::Stack::push(L, value.channels);
        lua_setfield(L, -2, "channels");
        haylen::lua::Stack::push(L, value.periodFrames);
        lua_setfield(L, -2, "periodFrames");
        haylen::lua::Stack::push(L, value.periods);
        lua_setfield(L, -2, "periods");
    }
};

} // namespace haylen::lua::audio
