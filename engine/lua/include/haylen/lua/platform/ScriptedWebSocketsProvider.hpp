// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `2b0f0fa525b0b7ffd3266a126b89f46bb2df3f09e742b4127b6d60bda48a2c16`.
#pragma once

#include <cstddef>
#include <lua.hpp>
#include <memory>
#include <span>
#include <string_view>

#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/platform/ScriptedWebSocketConnectionProvider.hpp"
#include "haylen/platform/WebSocketConnectionClient.hpp"
#include "haylen/platform/WebSocketsClient.hpp"
#include "haylen/platform/WebSocketsProvider.hpp"

namespace haylen::lua::platform {

// The provider of the service `haylen.platform.WebSockets` that a Lua table gives, calling the method of the table with the name of each function. The WebSocket client of a platform whose apps open no connection of their own on the event loop of the engine, such as the page of a browser, which the WebSockets of the engine connect through instead. The runtime of the platform provides it, and a port brings its own.
class ScriptedWebSocketsProvider final : public haylen::platform::WebSocketsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedWebSocketsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.WebSockets";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] haylen::platform::WebSocketConnectionClient open(std::string_view url, std::span<const HaylenString> protocols, HaylenCallback events) override {
        haylen::platform::WebSocketConnectionClient result{};
        // clang-format off
        runMethod("open", [&](lua_State* L) {
            haylen::lua::Stack::push(L, url);
            pushStringList(L, protocols);
            haylen::lua::ContractValues::pushCallback(L, events, &callPlatformWebSocketsEvent);
            callMethod(L, 3, 1);
            result = readPlatformWebSocketConnectionObject(L, -1, objects);
        });
        // clang-format on
        return result;
    }

  private:
    static void callPlatformWebSocketsEvent(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::platform::WebSocketsClient::Event value = readPlatformWebSocketsEvent(L, index, storage);
        const HaylenPlatformWebSocketsEvent converted = haylen::platform::WebSocketsClient::Event::toC(value);
        callback.invoke(converted.header);
    }

    static void pushStringList(lua_State* L, std::span<const HaylenString> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    [[nodiscard]] static haylen::platform::WebSocketConnectionClient readPlatformWebSocketConnectionObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.platform.WebSocketConnection", object)) {
            return haylen::platform::WebSocketConnectionClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::platform::ScriptedWebSocketConnectionProvider>();
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::platform::WebSocketConnectionClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.platform.WebSocketConnection", true);
        return haylen::platform::WebSocketConnectionClient();
    }

    [[nodiscard]] static haylen::platform::WebSocketsClient::Event readPlatformWebSocketsEvent(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::WebSocketsClient::Event result;
        lua_getfield(L, table, "kind");
        if (!lua_isnil(L, -1)) {
            result.kind = haylen::lua::Stack::read<haylen::platform::WebSocketsClient::EventKind>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "data");
        if (!lua_isnil(L, -1)) {
            result.data = haylen::lua::ContractValues::readBytes(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "message");
        if (!lua_isnil(L, -1)) {
            result.message = haylen::lua::Stack::read<haylen::platform::WebSocketConnectionClient::MessageKind>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "code");
        if (!lua_isnil(L, -1)) {
            result.code = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "text");
        if (!lua_isnil(L, -1)) {
            result.text = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        return result;
    }

    haylen::lua::ContractValues::Storage objects;
};

} // namespace haylen::lua::platform
