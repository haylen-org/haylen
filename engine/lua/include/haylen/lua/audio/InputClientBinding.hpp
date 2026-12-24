// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `293cdbcca85fd7eccba7f4cba24be4d8027e58409963370b3cea708865a9a781`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/audio/InputClient.hpp"
#include "haylen/audio/SinkClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::audio {

// The client of the service `haylen.audio.Input` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The audio input of the app, such as the microphone of the device, which a plugin of the microphone provides together with its permission, since the engine owns no permission. A recording writes into the sink of the engine from the thread that records, and the audio session of the app records while a recording is open, as a call when it processes the voice.
class InputClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.audio.Input";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"open", &open},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int open(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::InputClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto request = readAudioInputRequest(L, 2);
            const auto sink = readAudioSinkObject(L, 3);
            const auto result = client.open(request, sink);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.audio.Recording");
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::audio::InputClient::Request readAudioInputRequest(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::audio::InputClient::Request result;
        haylen::lua::ContractValues::readField(L, table, "sampleRate", [&] { result.sampleRate = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "channels", [&] { result.channels = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "processing", [&] { result.processing = haylen::lua::Stack::read<haylen::audio::InputClient::Processing>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::audio::SinkClient readAudioSinkObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.audio.Sink", object)) {
            return haylen::audio::SinkClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.audio.Sink", "The interface \"haylen.audio.Sink\" has the function \"write\", which runs on the realtime thread of the audio, while Lua runs only on the frame thread, so scripts cannot implement it. Implement it in the engine part of the plugin.");
        return haylen::audio::SinkClient();
    }
};

} // namespace haylen::lua::audio
