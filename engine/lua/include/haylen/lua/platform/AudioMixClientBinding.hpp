// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `7a8214e8efbdcd882e5cd3579d5ca5cb201b8c69fdd51c8c27f68f89cdfec79c`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/AudioMixClient.hpp"

namespace haylen::lua::platform {

// The client of the interface `haylen.platform.AudioMix` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The mix of the engine, which a playback of the audio output reads between its start and its stop from the one thread it plays on, such as the audio thread of the system or the run loop of a platform without threads. The engine keeps it until the playback that reads it is released.
class AudioMixClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.AudioMix";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 1> methods{{
            {nullptr, nullptr},
        }};
        return methods.data();
    }
};

} // namespace haylen::lua::platform
