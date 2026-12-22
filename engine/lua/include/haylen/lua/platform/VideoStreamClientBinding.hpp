// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `fbd9c1047a59f20cd2461e4d53ae0a8813bfd08f9a5b53ffbd8d0de1ca152e9e`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/VideoStreamClient.hpp"

namespace haylen::lua::platform {

// The client of the interface `haylen.platform.VideoStream` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A video stream of a plugin, which the app draws through `videoStream` of the handle of the plugin and which keeps only the newest frame. It lives as long as the process, so the plugin keeps it for good.
class VideoStreamClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.VideoStream";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"push", &push},
            {"pushGpuFrame", &pushGpuFrame},
            {"importsGpuFrames", &importsGpuFrames},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int push(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::VideoStreamClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto frame = readPlatformVideoStreamFrame(L, 2, storage);
            client.push(frame);
            return 0;
        });
        // clang-format on
    }

    static int pushGpuFrame(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::VideoStreamClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto frame = readPlatformVideoStreamGpuFrame(L, 2);
            const auto released = haylen::lua::ContractValues::readCallback(L, 3, &pushCPlatformVideoStreamReleased);
            client.pushGpuFrame(frame, released);
            return 0;
        });
        // clang-format on
    }

    static int importsGpuFrames(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::VideoStreamClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto kind = haylen::lua::Stack::read<haylen::platform::VideoStreamClient::BufferKind>(L, 2);
            const auto format = haylen::lua::Stack::read<haylen::platform::VideoStreamClient::BufferFormat>(L, 3);
            const auto result = client.importsGpuFrames(kind, format);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushCPlatformVideoStreamReleased(lua_State* L, const void* value) {
        pushPlatformVideoStreamReleased(L, haylen::platform::VideoStreamClient::Released::fromC(*static_cast<const HaylenPlatformVideoStreamReleased*>(value)));
    }

    static void pushPlatformVideoStreamReleased(lua_State* L, const haylen::platform::VideoStreamClient::Released& value) {
        lua_createtable(L, 0, 1);
        haylen::lua::Stack::push(L, value.timestamp);
        lua_setfield(L, -2, "timestamp");
    }

    [[nodiscard]] static haylen::platform::VideoStreamClient::Frame readPlatformVideoStreamFrame(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::VideoStreamClient::Frame result;
        lua_getfield(L, table, "pixels");
        if (!lua_isnil(L, -1)) {
            result.pixels = haylen::lua::ContractValues::readBytes(L, -1, storage);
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
        lua_getfield(L, table, "stride");
        if (!lua_isnil(L, -1)) {
            result.stride = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "timestamp");
        if (!lua_isnil(L, -1)) {
            result.timestamp = haylen::lua::Stack::read<double>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::platform::VideoStreamClient::GpuFrame readPlatformVideoStreamGpuFrame(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::VideoStreamClient::GpuFrame result;
        lua_getfield(L, table, "kind");
        if (!lua_isnil(L, -1)) {
            result.kind = haylen::lua::Stack::read<haylen::platform::VideoStreamClient::BufferKind>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "handle");
        if (!lua_isnil(L, -1)) {
            result.handle = haylen::lua::Stack::read<std::uint64_t>(L, -1);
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
        lua_getfield(L, table, "format");
        if (!lua_isnil(L, -1)) {
            result.format = haylen::lua::Stack::read<haylen::platform::VideoStreamClient::BufferFormat>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "matrix");
        if (!lua_isnil(L, -1)) {
            result.matrix = haylen::lua::Stack::read<haylen::platform::VideoStreamClient::ColorMatrix>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "range");
        if (!lua_isnil(L, -1)) {
            result.range = haylen::lua::Stack::read<haylen::platform::VideoStreamClient::ColorRange>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "stride");
        if (!lua_isnil(L, -1)) {
            result.stride = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "offset");
        if (!lua_isnil(L, -1)) {
            result.offset = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "chromaHandle");
        if (!lua_isnil(L, -1)) {
            result.chromaHandle = haylen::lua::Stack::read<std::int64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "chromaStride");
        if (!lua_isnil(L, -1)) {
            result.chromaStride = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "chromaOffset");
        if (!lua_isnil(L, -1)) {
            result.chromaOffset = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "modifier");
        if (!lua_isnil(L, -1)) {
            result.modifier = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "fence");
        if (!lua_isnil(L, -1)) {
            result.fence = haylen::lua::Stack::read<std::int64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "fenceValue");
        if (!lua_isnil(L, -1)) {
            result.fenceValue = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "timestamp");
        if (!lua_isnil(L, -1)) {
            result.timestamp = haylen::lua::Stack::read<double>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::platform
