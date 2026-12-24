// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `e7b15beffd9072e57df41486cf576dad246867b02f1e8257f7f4c78c2ae23510`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/audio/EffectClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::audio {

// The client of the interface `haylen.audio.Effect` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. Processes the sound of one voice or one bus inside the mixer, such as an effect that a plugin writes. The mixer prepares it on the frame thread each time it joins a voice or a bus, and processes it on the thread that mixes, where it neither allocates nor locks.
class EffectClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.audio.Effect";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"prepare", &prepare},
            {"getTail", &getTail},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int prepare(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::EffectClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto format = readAudioEffectFormat(L, 2);
            client.prepare(format);
            return 0;
        });
        // clang-format on
    }

    static int getTail(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::EffectClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getTail();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::EffectClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            haylen::lua::ContractValues::endObject(L, 1);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::audio::EffectClient::Format readAudioEffectFormat(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::audio::EffectClient::Format result;
        haylen::lua::ContractValues::readField(L, table, "sampleRate", [&] { result.sampleRate = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "channels", [&] { result.channels = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maxFrames", [&] { result.maxFrames = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::audio
