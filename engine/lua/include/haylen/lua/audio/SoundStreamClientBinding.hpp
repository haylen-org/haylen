// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `a504f78e8895d0f1c31f29c83cd2eee83ab49b0ae9009ff0683c52d7b7161958`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/audio/SoundStreamClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::audio {

// The client of the interface `haylen.audio.SoundStream` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. Frames of a sound or a file that decode one block after another into 32-bit floats interleaved by channel, in the channels and the sample rate of the sound, which one thread at a time reads.
class SoundStreamClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.audio.SoundStream";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 5> methods{{
            {"getFormat", &getFormat},
            {"read", &read},
            {"seek", &seek},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getFormat(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::SoundStreamClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getFormat();
            pushAudioSoundStreamFormat(L, result);
            return 1;
        });
        // clang-format on
    }

    static int read(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::SoundStreamClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto target = haylen::lua::ContractValues::readView(L, 2, storage);
            const auto result = client.read(target);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int seek(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::SoundStreamClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto frame = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            client.seek(frame);
            return 0;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::SoundStreamClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            haylen::lua::ContractValues::endObject(L, 1);
            return 0;
        });
        // clang-format on
    }

    static void pushAudioSoundStreamFormat(lua_State* L, const haylen::audio::SoundStreamClient::Format& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.sampleRate);
        lua_setfield(L, -2, "sampleRate");
        haylen::lua::Stack::push(L, value.channels);
        lua_setfield(L, -2, "channels");
        haylen::lua::Stack::push(L, value.frames);
        lua_setfield(L, -2, "frames");
    }
};

} // namespace haylen::lua::audio
