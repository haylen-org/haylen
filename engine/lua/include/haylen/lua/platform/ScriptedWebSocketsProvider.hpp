// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `1b38eb899ebe13bc4a5caacc054b33f403b9de76515f1c138d028d36f065b8d5`.
#pragma once

#include <cstddef>
#include <lua.hpp>
#include <memory>
#include <span>
#include <string>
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

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"open"});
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
            haylen::lua::ContractValues::handOver(L, -1, {}, "the caller of \"open\" of \"haylen.platform.WebSockets\", which the function returned it to");
        });
        // clang-format on
        return result;
    }

  protected:
    void unbindObjects() noexcept override {
        objects.unbindProviders();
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
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.platform.WebSocketConnection", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepUntilRelease(std::move(provider));
            return haylen::platform::WebSocketConnectionClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.platform.WebSocketConnection");
        return haylen::platform::WebSocketConnectionClient();
    }

    [[nodiscard]] static haylen::platform::WebSocketsClient::Event readPlatformWebSocketsEvent(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::WebSocketsClient::Event result;
        haylen::lua::ContractValues::readField(L, table, "kind", [&] { result.kind = haylen::lua::Stack::read<haylen::platform::WebSocketsClient::EventKind>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "data", [&] { result.data = haylen::lua::ContractValues::readBytes(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "messageKind", [&] { result.messageKind = haylen::lua::Stack::read<haylen::platform::WebSocketConnectionClient::MessageKind>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "closeCode", [&] { result.closeCode = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "code", [&] { result.code = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "protocol", [&] { result.protocol = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    haylen::lua::ContractValues::Storage objects;
};

} // namespace haylen::lua::platform
