// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `e5680cab2891c15079fee87c46235f55446bdf051b892c17ab7449ee79908d9d`.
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
#include "haylen/lua/platform/ScriptedWebTransportConnectionProvider.hpp"
#include "haylen/platform/WebTransportConnectionClient.hpp"
#include "haylen/platform/WebTransportsClient.hpp"
#include "haylen/platform/WebTransportsProvider.hpp"

namespace haylen::lua::platform {

// The provider of the service `haylen.platform.WebTransports` that a Lua table gives, calling the method of the table with the name of each function. The WebTransport client of a platform, whose connections reach a server over HTTP/3, each one a session with any number of streams, which either side opens, and with datagrams. The WebTransport connections and sessions of the engine connect through it. The runtime of the web provides it with the WebTransport of the browser, the plugin `haylen.net.quic` of the engine provides it over QUIC on the other platforms, and a port brings its own.
class ScriptedWebTransportsProvider final : public haylen::platform::WebTransportsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedWebTransportsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.WebTransports";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"open"});
    }

    [[nodiscard]] haylen::platform::WebTransportConnectionClient open(const haylen::platform::WebTransportsClient::Request& request, HaylenCallback events) override {
        haylen::platform::WebTransportConnectionClient result{};
        // clang-format off
        runMethod("open", [&](lua_State* L) {
            pushPlatformWebTransportsRequest(L, request);
            haylen::lua::ContractValues::pushCallback(L, events, &callPlatformWebTransportsEvent);
            callMethod(L, 2, 1);
            result = readPlatformWebTransportConnectionObject(L, -1, objects);
            haylen::lua::ContractValues::handOver(L, -1, {}, "the caller of \"open\" of \"haylen.platform.WebTransports\", which the function returned it to");
        });
        // clang-format on
        return result;
    }

  protected:
    void unbindObjects() noexcept override {
        objects.unbindProviders();
    }

  private:
    static void callPlatformWebTransportsEvent(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::platform::WebTransportsClient::Event value = readPlatformWebTransportsEvent(L, index, storage);
        const HaylenPlatformWebTransportsEvent converted = haylen::platform::WebTransportsClient::Event::toC(value);
        callback.invoke(converted.header);
    }

    static void pushPlatformWebTransportsHeader(lua_State* L, const haylen::platform::WebTransportsClient::Header& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.value);
        lua_setfield(L, -2, "value");
    }

    static void pushPlatformWebTransportsHeaderList(lua_State* L, std::span<const HaylenPlatformWebTransportsHeader> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushPlatformWebTransportsHeader(L, haylen::platform::WebTransportsClient::Header::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushPlatformWebTransportsRequest(lua_State* L, const haylen::platform::WebTransportsClient::Request& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.url);
        lua_setfield(L, -2, "url");
        pushPlatformWebTransportsHeaderList(L, value.headers);
        lua_setfield(L, -2, "headers");
        pushStringList(L, value.serverCertificateHashes);
        lua_setfield(L, -2, "serverCertificateHashes");
        haylen::lua::Stack::push(L, value.keepAlive);
        lua_setfield(L, -2, "keepAlive");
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
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.platform.WebTransportConnection", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepUntilRelease(std::move(provider));
            return haylen::platform::WebTransportConnectionClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.platform.WebTransportConnection");
        return haylen::platform::WebTransportConnectionClient();
    }

    [[nodiscard]] static haylen::platform::WebTransportsClient::Event readPlatformWebTransportsEvent(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::WebTransportsClient::Event result;
        haylen::lua::ContractValues::readField(L, table, "kind", [&] { result.kind = haylen::lua::Stack::read<haylen::platform::WebTransportsClient::EventKind>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "stream", [&] { result.stream = haylen::lua::Stack::read<std::int64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "bidirectional", [&] { result.bidirectional = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "closeCode", [&] { result.closeCode = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "data", [&] { result.data = haylen::lua::ContractValues::readBytes(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "maxDatagramSize", [&] { result.maxDatagramSize = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "roundTrip", [&] { result.roundTrip = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "code", [&] { result.code = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    haylen::lua::ContractValues::Storage objects;
};

} // namespace haylen::lua::platform
