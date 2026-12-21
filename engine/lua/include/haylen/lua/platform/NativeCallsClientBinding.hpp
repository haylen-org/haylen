// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `fba823cce4e4b7a6f3359e4948a5f95623a6c3787e5bb1d38d53c9d0e8ec1ca6`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/NativeCallsClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.NativeCalls` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The native parts of plugins in the language of the platform, such as Swift, Kotlin or JavaScript, which answer the calls of apps through `haylen.platform.NativeReplies` from any thread. A runtime provides it where its platform runs such parts, and the engine answers every call of a platform without it with the code `noHandler`, after the handlers of `haylen.platform.BridgeHandlers` had their turn.
class NativeCallsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.NativeCalls";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 6> methods{{
            {"getPlugins", &getPlugins},
            {"dispatch", &dispatch},
            {"cancel", &cancel},
            {"reportError", &reportError},
            {"deliver", &deliver},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getPlugins(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeCallsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getPlugins();
            pushPlatformNativeCallsPlugins(L, result);
            return 1;
        });
        // clang-format on
    }

    static int dispatch(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeCallsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto call = readPlatformNativeCallsCall(L, 2, storage);
            client.dispatch(call);
            return 0;
        });
        // clang-format on
    }

    static int cancel(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeCallsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto id = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            client.cancel(id);
            return 0;
        });
        // clang-format on
    }

    static int reportError(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeCallsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto report = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            client.reportError(report);
            return 0;
        });
        // clang-format on
    }

    static int deliver(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeCallsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto event = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto payload = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            client.deliver(event, payload);
            return 0;
        });
        // clang-format on
    }

    static void pushPlatformNativeCallsPlugins(lua_State* L, const haylen::platform::NativeCallsClient::Plugins& value) {
        lua_createtable(L, 0, 1);
        pushStringList(L, value.ids);
        lua_setfield(L, -2, "ids");
    }

    static void pushStringList(lua_State* L, std::span<const HaylenString> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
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
