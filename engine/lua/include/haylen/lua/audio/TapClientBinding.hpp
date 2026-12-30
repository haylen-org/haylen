// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `2fb50672c72df070bab461a36f50daa32760651e7302ee34373f803d8213296e`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/audio/TapClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::audio {

// The client of the interface `haylen.audio.Tap` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A tap on the mix as it leaves for the output, or on one bus of the mixer after its effects, which hears each block at the sample rate and in the channels of the mixer, such as to record the sound of the app, to draw its music or to send it to a plugin. The mix never waits for a tap and drops what does not fit.
class TapClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.audio.Tap";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 7> methods{{
            {"read", &read},
            {"getDroppedFrames", &getDroppedFrames},
            {"getFormat", &getFormat},
            {"getAvailableFrames", &getAvailableFrames},
            {"isOpen", &isOpen},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int read(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::TapClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto target = haylen::lua::ContractValues::readView(L, 2, storage);
            const auto result = client.read(target);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getDroppedFrames(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::TapClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getDroppedFrames();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getFormat(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::TapClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getFormat();
            pushAudioTapFormat(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getAvailableFrames(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::TapClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getAvailableFrames();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int isOpen(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::TapClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isOpen();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::TapClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            haylen::lua::ContractValues::endObject(L, 1);
            return 0;
        });
        // clang-format on
    }

    static void pushAudioTapFormat(lua_State* L, const haylen::audio::TapClient::Format& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.sampleRate);
        lua_setfield(L, -2, "sampleRate");
        haylen::lua::Stack::push(L, value.channels);
        lua_setfield(L, -2, "channels");
    }
};

} // namespace haylen::lua::audio
