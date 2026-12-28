// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `ed229e07392412fc25bbb3c8b381e66195e963266c6363b222120226319199b1`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/BridgeClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.Bridge` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The calls to the methods of plugins, their screens and their events, for code that is no script, such as a language runtime or a plugin that builds on the native part of another one. A plugin answers through `haylen.platform.BridgeHandlers` or a native part of its platform, and sends its events through `haylen.platform.NativeReplies`.
class BridgeClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.Bridge";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 6> methods{{
            {"call", &call},
            {"openScreen", &openScreen},
            {"cancel", &cancel},
            {"listen", &listen},
            {"removeListener", &removeListener},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int call(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::BridgeClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto call = readPlatformBridgeCall(L, 2, storage);
            const auto answer = haylen::lua::ContractValues::readCallback(L, 3, &pushCPlatformBridgeAnswer, storage);
            storage.handCallbacks();
            const auto result = client.call(call, answer);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int openScreen(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::BridgeClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto screen = readPlatformBridgeScreen(L, 2, storage);
            const auto answer = haylen::lua::ContractValues::readCallback(L, 3, &pushCPlatformBridgeAnswer, storage);
            storage.handCallbacks();
            const auto result = client.openScreen(screen, answer);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int cancel(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::BridgeClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto call = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.cancel(call);
            return 0;
        });
        // clang-format on
    }

    static int listen(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::BridgeClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto event = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto listener = haylen::lua::ContractValues::readCallback(L, 3, &pushCPlatformBridgeEvent, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.handCallbacks();
            const auto result = client.listen(event, listener, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int removeListener(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::BridgeClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto listener = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.removeListener(listener);
            return 0;
        });
        // clang-format on
    }

    static void pushBytesList(lua_State* L, std::span<const HaylenBytes> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::ContractValues::pushBytes(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushCPlatformBridgeAnswer(lua_State* L, const void* value) {
        pushPlatformBridgeAnswer(L, haylen::core::ContractStruct::read<haylen::platform::BridgeClient::Answer>(value));
    }

    static void pushCPlatformBridgeEvent(lua_State* L, const void* value) {
        pushPlatformBridgeEvent(L, haylen::core::ContractStruct::read<haylen::platform::BridgeClient::Event>(value));
    }

    static void pushPlatformBridgeAnswer(lua_State* L, const haylen::platform::BridgeClient::Answer& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.ok);
        lua_setfield(L, -2, "ok");
        haylen::lua::Stack::push(L, value.value);
        lua_setfield(L, -2, "value");
        pushBytesList(L, value.buffers);
        lua_setfield(L, -2, "buffers");
        pushViewList(L, value.views);
        lua_setfield(L, -2, "views");
    }

    static void pushPlatformBridgeEvent(lua_State* L, const haylen::platform::BridgeClient::Event& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.payload);
        lua_setfield(L, -2, "payload");
        pushBytesList(L, value.buffers);
        lua_setfield(L, -2, "buffers");
        pushViewList(L, value.views);
        lua_setfield(L, -2, "views");
    }

    static void pushViewList(lua_State* L, std::span<varn_dataview* const> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::ContractValues::pushView(L, items[position]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    [[nodiscard]] static std::span<const HaylenBytes> readBytesList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenBytes> items = storage.makeItems<HaylenBytes>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::core::ContractValues::toC(haylen::lua::ContractValues::readBytes(L, -1, storage)); });
        }
        return items;
    }

    [[nodiscard]] static haylen::platform::BridgeClient::Call readPlatformBridgeCall(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::BridgeClient::Call result;
        haylen::lua::ContractValues::readField(L, table, "method", [&] { result.method = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "params", [&] { result.params = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "buffers", [&] { result.buffers = readBytesList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "timeout", [&] { result.timeout = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "owner", [&] { result.owner = haylen::lua::ContractValues::readOwner(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::platform::BridgeClient::Screen readPlatformBridgeScreen(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::BridgeClient::Screen result;
        haylen::lua::ContractValues::readField(L, table, "plugin", [&] { result.plugin = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "screen", [&] { result.screen = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "params", [&] { result.params = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "buffers", [&] { result.buffers = readBytesList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "state", [&] { result.state = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "translucent", [&] { result.translucent = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "timeout", [&] { result.timeout = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "owner", [&] { result.owner = haylen::lua::ContractValues::readOwner(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::platform
