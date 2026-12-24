// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `34df6efc5ab69dbec13ea0f149916c32d881af0d2071cfeafee5636909518e92`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/audio/RecordingClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::audio {

// The client of the interface `haylen.audio.Recording` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. One opening of the audio input, which the engine starts once it read its format and stops and releases when the app closes the input. The start and the stop never fail, and a recording that stops working after it opened says why through `getFailure`.
class RecordingClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.audio.Recording";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 6> methods{{
            {"getFormat", &getFormat},
            {"start", &start},
            {"stop", &stop},
            {"getFailure", &getFailure},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getFormat(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::RecordingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getFormat();
            pushAudioRecordingFormat(L, result);
            return 1;
        });
        // clang-format on
    }

    static int start(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::RecordingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.start();
            return 0;
        });
        // clang-format on
    }

    static int stop(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::RecordingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.stop();
            return 0;
        });
        // clang-format on
    }

    static int getFailure(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::RecordingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getFailure();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::RecordingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            haylen::lua::ContractValues::endObject(L, 1);
            return 0;
        });
        // clang-format on
    }

    static void pushAudioRecordingFormat(lua_State* L, const haylen::audio::RecordingClient::Format& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.sampleRate);
        lua_setfield(L, -2, "sampleRate");
        haylen::lua::Stack::push(L, value.channels);
        lua_setfield(L, -2, "channels");
    }
};

} // namespace haylen::lua::audio
