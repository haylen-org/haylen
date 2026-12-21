// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `0d1cf0e3e878bf405f66c70c4c4ec87385f1c5e7b3d192fbc111568e27e5fbae`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/audio/TapClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::audio {

// The client of the interface `haylen.audio.Tap` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A tap on the master bus of the mixer, which hears each block of the mix as it leaves for the output, at the sample rate and in the channels of the mixer, such as to record the sound of the app or to send it to a plugin. The mix never waits for a tap and drops what does not fit.
class TapClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.audio.Tap";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"read", &read},
            {"getDroppedFrames", &getDroppedFrames},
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

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::TapClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::audio
