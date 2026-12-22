// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `e0c7af7796c4b9417a9796dda3cf27cbe3b1961d88c9d9b1c56d80a450993fe5`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/audio/SinkClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::audio {

// The client of the interface `haylen.audio.Sink` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. Where a recording of the audio input writes its samples, which the engine keeps until the recording that writes into it is released.
class SinkClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.audio.Sink";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 1> methods{{
            {nullptr, nullptr},
        }};
        return methods.data();
    }
};

} // namespace haylen::lua::audio
