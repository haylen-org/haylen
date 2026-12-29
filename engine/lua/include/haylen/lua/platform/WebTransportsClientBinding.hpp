// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `7ca94e86b0925d25953841e9920dae05ea49189083b876ea7f509dd7cd9f40d3`.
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
#include "haylen/platform/WebTransportsClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.WebTransports` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The WebTransport client of a platform, whose connections reach a server over HTTP/3, each one a session with any number of streams, which either side opens, and with datagrams. The WebTransport connections and sessions of the engine connect through it. The runtime of the web provides it with the WebTransport of the browser, the plugin `haylen.net.quic` of the engine provides it over QUIC on the other platforms, and a port brings its own.
class WebTransportsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.WebTransports";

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
            const haylen::platform::WebTransportsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto request = readPlatformWebTransportsRequest(L, 2, storage);
            const auto events = haylen::lua::ContractValues::readCallback(L, 3, &pushCPlatformWebTransportsEvent, storage);
            storage.handCallbacks();
            const auto result = client.open(request, events);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.platform.WebTransportConnection");
            return 1;
        });
        // clang-format on
    }

    static void pushCPlatformWebTransportsEvent(lua_State* L, const void* value) {
        pushPlatformWebTransportsEvent(L, haylen::core::ContractStruct::read<haylen::platform::WebTransportsClient::Event>(value));
    }

    static void pushPlatformWebTransportsEvent(lua_State* L, const haylen::platform::WebTransportsClient::Event& value) {
        lua_createtable(L, 0, 9);
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::Stack::push(L, value.stream);
        lua_setfield(L, -2, "stream");
        haylen::lua::Stack::push(L, value.bidirectional);
        lua_setfield(L, -2, "bidirectional");
        haylen::lua::Stack::push(L, value.closeCode);
        lua_setfield(L, -2, "closeCode");
        haylen::lua::ContractValues::pushBytes(L, value.data);
        lua_setfield(L, -2, "data");
        haylen::lua::Stack::push(L, value.maxDatagramSize);
        lua_setfield(L, -2, "maxDatagramSize");
        haylen::lua::Stack::push(L, value.roundTrip);
        lua_setfield(L, -2, "roundTrip");
        haylen::lua::Stack::push(L, value.code);
        lua_setfield(L, -2, "code");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    [[nodiscard]] static haylen::platform::WebTransportsClient::Header readPlatformWebTransportsHeader(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::WebTransportsClient::Header result;
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "value", [&] { result.value = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenPlatformWebTransportsHeader> readPlatformWebTransportsHeaderList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenPlatformWebTransportsHeader> items = storage.makeItems<HaylenPlatformWebTransportsHeader>(count);
        const std::span<haylen::platform::WebTransportsClient::Header> values = storage.makeItems<haylen::platform::WebTransportsClient::Header>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readPlatformWebTransportsHeader(L, -1, storage); });
            items[position] = haylen::platform::WebTransportsClient::Header::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::platform::WebTransportsClient::Request readPlatformWebTransportsRequest(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::WebTransportsClient::Request result;
        haylen::lua::ContractValues::readField(L, table, "url", [&] { result.url = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "headers", [&] { result.headers = readPlatformWebTransportsHeaderList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "serverCertificateHashes", [&] { result.serverCertificateHashes = readStringList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "keepAlive", [&] { result.keepAlive = haylen::lua::Stack::read<float>(L, -1); });
        return result;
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
