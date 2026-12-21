// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `5789f6e43fb037603314f152d56baffc435692e6bd6f88e1693d731117c7c87f`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/NativeRepliesClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.NativeReplies` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. What the native parts of plugins answer the engine, which the runtime of every platform hands over from any thread: the results of calls, their events and the ends of screens. Results and events that arrive while no app runs are dropped, besides the events that engine parts keep for the next app, and the end of a screen waits for the next app. The plugin of the runtime provides it.
class NativeRepliesClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.NativeReplies";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 7> methods{{
            {"resolve", &resolve},
            {"emit", &emit},
            {"finishScreen", &finishScreen},
            {"restoreScreen", &restoreScreen},
            {"addListener", &addListener},
            {"removeListener", &removeListener},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int resolve(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeRepliesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto reply = readPlatformNativeRepliesReply(L, 2, storage);
            client.resolve(reply);
            return 0;
        });
        // clang-format on
    }

    static int emit(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeRepliesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto event = readPlatformNativeRepliesEvent(L, 2, storage);
            client.emit(event);
            return 0;
        });
        // clang-format on
    }

    static int finishScreen(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeRepliesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto reply = readPlatformNativeRepliesReply(L, 2, storage);
            client.finishScreen(reply);
            return 0;
        });
        // clang-format on
    }

    static int restoreScreen(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeRepliesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto restored = readPlatformNativeRepliesRestored(L, 2, storage);
            client.restoreScreen(restored);
            return 0;
        });
        // clang-format on
    }

    static int addListener(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeRepliesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto event = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.addListener(event);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int removeListener(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeRepliesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto listener = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            client.removeListener(listener);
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

    [[nodiscard]] static haylen::platform::NativeRepliesClient::Event readPlatformNativeRepliesEvent(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::NativeRepliesClient::Event result;
        lua_getfield(L, table, "name");
        if (!lua_isnil(L, -1)) {
            result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "payload");
        if (!lua_isnil(L, -1)) {
            result.payload = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "buffers");
        if (!lua_isnil(L, -1)) {
            result.buffers = readBytesList(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "retain");
        if (!lua_isnil(L, -1)) {
            result.retain = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "batched");
        if (!lua_isnil(L, -1)) {
            result.batched = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "keep");
        if (!lua_isnil(L, -1)) {
            result.keep = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::platform::NativeRepliesClient::Reply readPlatformNativeRepliesReply(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::NativeRepliesClient::Reply result;
        lua_getfield(L, table, "id");
        if (!lua_isnil(L, -1)) {
            result.id = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "ok");
        if (!lua_isnil(L, -1)) {
            result.ok = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "value");
        if (!lua_isnil(L, -1)) {
            result.value = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "buffers");
        if (!lua_isnil(L, -1)) {
            result.buffers = readBytesList(L, -1, storage);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::platform::NativeRepliesClient::Restored readPlatformNativeRepliesRestored(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::NativeRepliesClient::Restored result;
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
        lua_getfield(L, table, "state");
        if (!lua_isnil(L, -1)) {
            result.state = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "ok");
        if (!lua_isnil(L, -1)) {
            result.ok = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "value");
        if (!lua_isnil(L, -1)) {
            result.value = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "buffers");
        if (!lua_isnil(L, -1)) {
            result.buffers = readBytesList(L, -1, storage);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::platform
