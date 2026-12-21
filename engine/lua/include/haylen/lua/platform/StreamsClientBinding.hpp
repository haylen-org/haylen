// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `ae71a618f88ac67a70255b0b4dac4f9b2a6c67fdce15092466ad6a6d4b21d7e2`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/StreamsClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.Streams` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The video and audio streams of plugins, such as the frames of a camera or the samples of a microphone, which the app draws and plays by the id of the plugin and the name of the stream. A stream lives as long as the process, so it outlives the apps that restart under it. The plugin of the runtime provides it.
class StreamsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.Streams";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"openVideo", &openVideo},
            {"openAudio", &openAudio},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int openVideo(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::StreamsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto options = readPlatformStreamsVideoOptions(L, 2, storage);
            const auto result = client.openVideo(options);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.platform.VideoStream");
            return 1;
        });
        // clang-format on
    }

    static int openAudio(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::StreamsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto options = readPlatformStreamsAudioOptions(L, 2, storage);
            const auto result = client.openAudio(options);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.platform.AudioStream");
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::platform::StreamsClient::AudioOptions readPlatformStreamsAudioOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::StreamsClient::AudioOptions result;
        lua_getfield(L, table, "plugin");
        if (!lua_isnil(L, -1)) {
            result.plugin = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "name");
        if (!lua_isnil(L, -1)) {
            result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "sampleRate");
        if (!lua_isnil(L, -1)) {
            result.sampleRate = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "channels");
        if (!lua_isnil(L, -1)) {
            result.channels = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "format");
        if (!lua_isnil(L, -1)) {
            result.format = haylen::lua::Stack::read<haylen::platform::StreamsClient::SampleFormat>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "capacity");
        if (!lua_isnil(L, -1)) {
            result.capacity = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::platform::StreamsClient::VideoOptions readPlatformStreamsVideoOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::StreamsClient::VideoOptions result;
        lua_getfield(L, table, "plugin");
        if (!lua_isnil(L, -1)) {
            result.plugin = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "name");
        if (!lua_isnil(L, -1)) {
            result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "format");
        if (!lua_isnil(L, -1)) {
            result.format = haylen::lua::Stack::read<haylen::platform::StreamsClient::PixelFormat>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "width");
        if (!lua_isnil(L, -1)) {
            result.width = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "height");
        if (!lua_isnil(L, -1)) {
            result.height = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::platform
