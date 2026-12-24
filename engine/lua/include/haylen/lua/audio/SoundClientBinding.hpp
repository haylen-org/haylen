// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `31baf5621d41c4c96beebd0f7e019f87615dd9be43a674f8473d972a290e3c60`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/audio/SoundClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::audio {

// The client of the interface `haylen.audio.Sound` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. Audio that the mixer plays, such as a sound that the engine decoded or streams from a file, or the audio of a plugin, which a mixer of a plugin reads through `open` and the built-in mixer plays as it plays a streamed sound.
class SoundClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.audio.Sound";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 5> methods{{
            {"getInfo", &getInfo},
            {"open", &open},
            {"share", &share},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getInfo(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::SoundClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getInfo();
            pushAudioSoundInfo(L, result);
            return 1;
        });
        // clang-format on
    }

    static int open(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::SoundClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.open();
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.audio.SoundStream");
            return 1;
        });
        // clang-format on
    }

    static int share(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::SoundClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.share();
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.audio.Sound");
            return 1;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::SoundClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            haylen::lua::ContractValues::endObject(L, 1);
            return 0;
        });
        // clang-format on
    }

    static void pushAudioSoundInfo(lua_State* L, const haylen::audio::SoundClient::Info& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.sampleRate);
        lua_setfield(L, -2, "sampleRate");
        haylen::lua::Stack::push(L, value.channels);
        lua_setfield(L, -2, "channels");
        haylen::lua::Stack::push(L, value.frames);
        lua_setfield(L, -2, "frames");
        haylen::lua::Stack::push(L, value.streamed);
        lua_setfield(L, -2, "streamed");
    }
};

} // namespace haylen::lua::audio
