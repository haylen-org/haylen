// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `b76ad5a05a83b01f45bed61fa9205a8e6c106dbd7e38a4be5c79882419c48249`.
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
#include "haylen/lua/platform/ScriptedWebTransportConnectionProvider.hpp"
#include "haylen/platform/WebTransportConnectionClient.hpp"
#include "haylen/platform/WebTransportsClient.hpp"
#include "haylen/platform/WebTransportsProvider.hpp"

namespace haylen::lua::platform {

// The provider of the service `haylen.platform.WebTransports` that a Lua table gives, calling the method of the table with the name of each function. The WebTransport client of a platform, whose connections reach a server over HTTP/3 with two bidirectional streams, which the connection opens once the session is ready, and the datagrams of the session. The WebTransport sessions of the engine connect through it. The runtime of the web provides it with the WebTransport of the browser, the plugin `haylen.net.quic` of the engine provides it over QUIC on the other platforms, and a port brings its own.
class ScriptedWebTransportsProvider final : public haylen::platform::WebTransportsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedWebTransportsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.WebTransports";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] haylen::platform::WebTransportConnectionClient open(std::string_view url, std::span<const HaylenString> serverCertificateHashes, HaylenCallback events) override {
        haylen::platform::WebTransportConnectionClient result{};
        // clang-format off
        runMethod("open", [&](lua_State* L) {
            haylen::lua::Stack::push(L, url);
            pushStringList(L, serverCertificateHashes);
            haylen::lua::ContractValues::pushCallback(L, events, &callPlatformWebTransportsEvent);
            callMethod(L, 3, 1);
            result = readPlatformWebTransportConnectionObject(L, -1, objects);
        });
        // clang-format on
        return result;
    }

  private:
    static void callPlatformWebTransportsEvent(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::platform::WebTransportsClient::Event value = readPlatformWebTransportsEvent(L, index, storage);
        const HaylenPlatformWebTransportsEvent converted = haylen::platform::WebTransportsClient::Event::toC(value);
        callback.invoke(converted.header);
    }

    static void pushStringList(lua_State* L, std::span<const HaylenString> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    [[nodiscard]] static haylen::platform::WebTransportConnectionClient readPlatformWebTransportConnectionObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.platform.WebTransportConnection", object)) {
            return haylen::platform::WebTransportConnectionClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::platform::ScriptedWebTransportConnectionProvider>();
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::platform::WebTransportConnectionClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.platform.WebTransportConnection", true);
        return haylen::platform::WebTransportConnectionClient();
    }

    [[nodiscard]] static haylen::platform::WebTransportsClient::Event readPlatformWebTransportsEvent(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::WebTransportsClient::Event result;
        lua_getfield(L, table, "kind");
        if (!lua_isnil(L, -1)) {
            result.kind = haylen::lua::Stack::read<haylen::platform::WebTransportsClient::EventKind>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "stream");
        if (!lua_isnil(L, -1)) {
            result.stream = haylen::lua::Stack::read<haylen::platform::WebTransportConnectionClient::Stream>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "data");
        if (!lua_isnil(L, -1)) {
            result.data = haylen::lua::ContractValues::readBytes(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "maxDatagramSize");
        if (!lua_isnil(L, -1)) {
            result.maxDatagramSize = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "roundTrip");
        if (!lua_isnil(L, -1)) {
            result.roundTrip = haylen::lua::Stack::read<double>(L, -1);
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
