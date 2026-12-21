// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `61cfa10222314c0c0a6754211b21dce5443563dfa69fead7de25bf204dc1b6b0`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/VideoDecoderClient.hpp"

namespace haylen::lua::platform {

// The client of the interface `haylen.platform.VideoDecoder` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A decoder of one video file, which the video of the engine reads. Most decoders decode ahead of the playback on a worker of the task pool, one call at a time, and the video presents each frame at its time on its own clock. A decoder with a clock of its own, such as the video element of a browser, plays by itself on the frame thread instead: the video tells it to play and to pause, follows its time and shows the newest frame it decoded. Such a decoder may learn its size and its length after it opens, and answers a width of 0 until it knows them, while its reads of frames report its errors. The one who receives a decoder lets it go once with `release`, and no call reaches it after that.
class VideoDecoderClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.VideoDecoder";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 9> methods{{
            {"getInfo", &getInfo},
            {"readFrame", &readFrame},
            {"readAudio", &readAudio},
            {"seek", &seek},
            {"play", &play},
            {"pause", &pause},
            {"getTime", &getTime},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getInfo(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::VideoDecoderClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getInfo();
            pushPlatformVideoDecoderInfo(L, result);
            return 1;
        });
        // clang-format on
    }

    static int readFrame(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::VideoDecoderClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.readFrame();
            pushPlatformVideoDecoderFrame(L, result);
            return 1;
        });
        // clang-format on
    }

    static int readAudio(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::VideoDecoderClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto until = haylen::lua::Stack::read<double>(L, 2);
            const auto result = client.readAudio(until);
            pushPlatformVideoDecoderAudio(L, result);
            return 1;
        });
        // clang-format on
    }

    static int seek(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::VideoDecoderClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto seconds = haylen::lua::Stack::read<double>(L, 2);
            client.seek(seconds);
            return 0;
        });
        // clang-format on
    }

    static int play(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::VideoDecoderClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto rate = haylen::lua::Stack::read<double>(L, 2);
            client.play(rate);
            return 0;
        });
        // clang-format on
    }

    static int pause(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::VideoDecoderClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.pause();
            return 0;
        });
        // clang-format on
    }

    static int getTime(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::VideoDecoderClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getTime();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::VideoDecoderClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            return 0;
        });
        // clang-format on
    }

    static void pushF32List(lua_State* L, std::span<const float> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, items[position]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushPlatformVideoDecoderAudio(lua_State* L, const haylen::platform::VideoDecoderClient::Audio& value) {
        lua_createtable(L, 0, 2);
        pushF32List(L, value.samples);
        lua_setfield(L, -2, "samples");
        haylen::lua::Stack::push(L, value.ended);
        lua_setfield(L, -2, "ended");
    }

    static void pushPlatformVideoDecoderFrame(lua_State* L, const haylen::platform::VideoDecoderClient::Frame& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.read);
        lua_setfield(L, -2, "read");
        haylen::lua::ContractValues::pushBytes(L, value.pixels);
        lua_setfield(L, -2, "pixels");
        haylen::lua::Stack::push(L, value.width);
        lua_setfield(L, -2, "width");
        haylen::lua::Stack::push(L, value.height);
        lua_setfield(L, -2, "height");
        haylen::lua::Stack::push(L, value.time);
        lua_setfield(L, -2, "time");
    }

    static void pushPlatformVideoDecoderInfo(lua_State* L, const haylen::platform::VideoDecoderClient::Info& value) {
        lua_createtable(L, 0, 6);
        haylen::lua::Stack::push(L, value.duration);
        lua_setfield(L, -2, "duration");
        haylen::lua::Stack::push(L, value.width);
        lua_setfield(L, -2, "width");
        haylen::lua::Stack::push(L, value.height);
        lua_setfield(L, -2, "height");
        haylen::lua::Stack::push(L, value.sampleRate);
        lua_setfield(L, -2, "sampleRate");
        haylen::lua::Stack::push(L, value.channels);
        lua_setfield(L, -2, "channels");
        haylen::lua::Stack::push(L, value.clocked);
        lua_setfield(L, -2, "clocked");
    }
};

} // namespace haylen::lua::platform
