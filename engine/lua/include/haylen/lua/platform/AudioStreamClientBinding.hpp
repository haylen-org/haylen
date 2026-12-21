// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `e5fcbe7f9cfb260fa2a9a3a119ce1cddfade5c9775a46582af8d3a44abad80d9`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/AudioStreamClient.hpp"

namespace haylen::lua::platform {

// The client of the interface `haylen.platform.AudioStream` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. An audio stream of a plugin, which the app plays through `audioStream` of the handle of the plugin from a ring of samples. It lives as long as the process, so the plugin keeps it for good.
class AudioStreamClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.AudioStream";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"push", &push},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int push(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::AudioStreamClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto samples = haylen::lua::ContractValues::readBytes(L, 2, storage);
            const auto result = client.push(samples);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::platform
