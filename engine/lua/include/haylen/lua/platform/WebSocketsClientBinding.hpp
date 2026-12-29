// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `7c6893759734b4c73606fdeb8823e70dae97aa7401275f6c19fe97cb7563ec87`.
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
#include "haylen/platform/WebSocketsClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.WebSockets` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The WebSocket client of a platform whose apps open no connection of their own on the event loop of the engine, such as the page of a browser, which the WebSockets of the engine connect through instead. The runtime of the platform provides it, and a port brings its own.
class WebSocketsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.WebSockets";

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
            const haylen::platform::WebSocketsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto url = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto protocols = readStringList(L, 3, storage);
            const auto events = haylen::lua::ContractValues::readCallback(L, 4, &pushCPlatformWebSocketsEvent, storage);
            storage.handCallbacks();
            const auto result = client.open(url, protocols, events);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.platform.WebSocketConnection");
            return 1;
        });
        // clang-format on
    }

    static void pushCPlatformWebSocketsEvent(lua_State* L, const void* value) {
        pushPlatformWebSocketsEvent(L, haylen::core::ContractStruct::read<haylen::platform::WebSocketsClient::Event>(value));
    }

    static void pushPlatformWebSocketsEvent(lua_State* L, const haylen::platform::WebSocketsClient::Event& value) {
        lua_createtable(L, 0, 7);
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::ContractValues::pushBytes(L, value.data);
        lua_setfield(L, -2, "data");
        haylen::lua::Stack::push(L, value.messageKind);
        lua_setfield(L, -2, "messageKind");
        haylen::lua::Stack::push(L, value.closeCode);
        lua_setfield(L, -2, "closeCode");
        haylen::lua::Stack::push(L, value.code);
        lua_setfield(L, -2, "code");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
        haylen::lua::Stack::push(L, value.protocol);
        lua_setfield(L, -2, "protocol");
    }

    [[nodiscard]] static std::span<const HaylenString> readStringList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenString> items = storage.makeItems<HaylenString>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::core::ContractValues::toC(storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1))); });
        }
        return items;
    }
};

} // namespace haylen::lua::platform
