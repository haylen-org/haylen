// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `60fbfe421a5a649ef500f6f23e119f8743d607bd32db0679f9e5a2a268e88abc`.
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
            const haylen::platform::VideoStreamClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto frame = readPlatformVideoStreamFrame(L, 2, storage);
            client.push(frame);
            return 0;
        });
        // clang-format on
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
};

} // namespace haylen::lua::platform
