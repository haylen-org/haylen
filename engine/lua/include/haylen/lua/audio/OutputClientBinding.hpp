// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `4559ecb51d63a1158b9461d2d6912188678ac5c7472ec7facf3a27a615369edb`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/audio/MixClient.hpp"
#include "haylen/audio/OutputClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::audio {

// The client of the service `haylen.audio.Output` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The audio output that plays what the mixer of an app mixes, whose playback reads the mix on the realtime thread of the output. A runtime provides it where the audio library of the engine knows no output of the system, such as the page of a browser, whose playback is an audio worklet, or the output of a port, and a plugin provides it to play the mix anywhere else, such as the output of a professional sound card or a file. Without it the mixer plays through the device of the system that the audio library of the engine opens, and the mixer of a port with neither keeps time without sound, as a device that nobody hears would play.
class OutputClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.audio.Output";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"open", &open},
            {"getRouteChannels", &getRouteChannels},
            {"getRouteChanges", &getRouteChanges},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int open(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::OutputClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto request = readAudioOutputRequest(L, 2);
            const auto mix = readAudioMixObject(L, 3);
            const auto result = client.open(request, mix);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.audio.Playback");
            return 1;
        });
        // clang-format on
    }

    static int getRouteChannels(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::OutputClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getRouteChannels();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getRouteChanges(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::OutputClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getRouteChanges();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::audio::MixClient readAudioMixObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.audio.Mix", object)) {
            return haylen::audio::MixClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.audio.Mix", "The interface \"haylen.audio.Mix\" has the function \"render\", which runs on the realtime thread of the audio, while Lua runs only on the frame thread, so scripts cannot implement it. Implement it in the engine part of the plugin.");
        return haylen::audio::MixClient();
    }

    [[nodiscard]] static haylen::audio::OutputClient::Request readAudioOutputRequest(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::audio::OutputClient::Request result;
        haylen::lua::ContractValues::readField(L, table, "sampleRate", [&] { result.sampleRate = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "channels", [&] { result.channels = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "latency", [&] { result.latency = haylen::lua::Stack::read<haylen::audio::OutputClient::Latency>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::audio
