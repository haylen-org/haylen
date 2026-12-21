// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `7c21db8597337e289c23352b1ea0a62253af5e60a7ae5c935e43129e644f49a5`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/ScreensClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.Screens` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The screens of plugins in the language of the platform, such as a paywall, a sign-in flow or a payment page, which show over the app until they end with one result through `haylen.platform.NativeReplies`. A runtime provides it where its platform shows such screens, and the engine ends every screen of a platform without it with the code `noHandler`.
class ScreensClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.Screens";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"open", &open},
            {"cancel", &cancel},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int open(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::ScreensClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto request = readPlatformScreensRequest(L, 2, storage);
            client.open(request);
            return 0;
        });
        // clang-format on
    }

    static int cancel(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::ScreensClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto id = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            client.cancel(id);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static std::span<const HaylenBytes> readBytesList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenBytes> items = storage.makeItems<HaylenBytes>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            items[position] = haylen::core::ContractValues::toC(haylen::lua::ContractValues::readBytes(L, -1, storage));
            lua_pop(L, 1);
        }
        return items;
    }

    [[nodiscard]] static haylen::platform::ScreensClient::Request readPlatformScreensRequest(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::ScreensClient::Request result;
        lua_getfield(L, table, "id");
        if (!lua_isnil(L, -1)) {
            result.id = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "plugin");
        if (!lua_isnil(L, -1)) {
            result.plugin = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "screen");
        if (!lua_isnil(L, -1)) {
            result.screen = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "params");
        if (!lua_isnil(L, -1)) {
            result.params = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "buffers");
        if (!lua_isnil(L, -1)) {
            result.buffers = readBytesList(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "views");
        if (!lua_isnil(L, -1)) {
            result.views = readViewList(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "state");
        if (!lua_isnil(L, -1)) {
            result.state = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "opaque");
        if (!lua_isnil(L, -1)) {
            result.opaque = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static std::span<varn_dataview* const> readViewList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<varn_dataview*> items = storage.makeItems<varn_dataview*>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            items[position] = haylen::lua::ContractValues::readView(L, -1, storage);
            lua_pop(L, 1);
        }
        return items;
    }
};

} // namespace haylen::lua::platform
