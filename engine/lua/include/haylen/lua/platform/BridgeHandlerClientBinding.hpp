// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `5795f22cdb8ae0f10e3201561b8c0b694d55ad2bce7479189f219bd807281c63`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/BridgeHandlerClient.hpp"
#include "haylen/platform/NativeCallsClient.hpp"

namespace haylen::lua::platform {

// The client of the interface `haylen.platform.BridgeHandler` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The handler of the calls of apps to one method, which a plugin adds to `haylen.platform.BridgeHandlers` and which answers each call exactly once through `resolve` of `haylen.platform.NativeReplies`, at once or later from any thread.
class BridgeHandlerClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.BridgeHandler";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"call", &call},
            {"cancel", &cancel},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int call(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::BridgeHandlerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto call = readPlatformNativeCallsCall(L, 2, storage);
            client.call(call);
            return 0;
        });
        // clang-format on
    }

    static int cancel(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::BridgeHandlerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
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

    [[nodiscard]] static haylen::platform::NativeCallsClient::Call readPlatformNativeCallsCall(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::NativeCallsClient::Call result;
        lua_getfield(L, table, "id");
        if (!lua_isnil(L, -1)) {
            result.id = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "method");
        if (!lua_isnil(L, -1)) {
            result.method = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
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
