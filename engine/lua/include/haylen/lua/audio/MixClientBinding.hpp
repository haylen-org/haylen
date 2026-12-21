// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `85559a59ef8deaf006b2466a22bf897882b811fe66e367d3179e1f759cbea9be`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/audio/MixClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::audio {

// The client of the interface `haylen.audio.Mix` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The mix of the engine, which a playback of the audio output reads between its start and its stop from the one thread it plays on, such as the audio thread of the system or the run loop of a platform without threads. The engine keeps it until the playback that reads it is released.
class MixClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.audio.Mix";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 1> methods{{
            {nullptr, nullptr},
        }};
        return methods.data();
    }
};

} // namespace haylen::lua::audio
