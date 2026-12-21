// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `4a617734d65a2cb3fcb2441956d19e6434e443e21e7cfea3c8c8681d71038915`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/WebTransportsClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.WebTransports` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The WebTransport client of a platform, whose connections reach a server over HTTP/3 with two bidirectional streams, which the connection opens once the session is ready, and the datagrams of the session. The WebTransport sessions of the engine connect through it. The runtime of the web provides it with the WebTransport of the browser, the plugin `haylen.net.quic` of the engine provides it over QUIC on the other platforms, and a port brings its own.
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
            const auto url = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto serverCertificateHashes = readStringList(L, 3, storage);
            const auto events = haylen::lua::ContractValues::readCallback(L, 4, &pushCPlatformWebTransportsEvent);
            const auto result = client.open(url, serverCertificateHashes, events);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.platform.WebTransportConnection");
            return 1;
        });
        // clang-format on
    }

    static void pushCPlatformWebTransportsEvent(lua_State* L, const void* value) {
        pushPlatformWebTransportsEvent(L, haylen::platform::WebTransportsClient::Event::fromC(*static_cast<const HaylenPlatformWebTransportsEvent*>(value)));
    }

    static void pushPlatformWebTransportsEvent(lua_State* L, const haylen::platform::WebTransportsClient::Event& value) {
        lua_createtable(L, 0, 6);
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::Stack::push(L, value.stream);
        lua_setfield(L, -2, "stream");
        haylen::lua::ContractValues::pushBytes(L, value.data);
        lua_setfield(L, -2, "data");
        haylen::lua::Stack::push(L, value.maxDatagramSize);
        lua_setfield(L, -2, "maxDatagramSize");
        haylen::lua::Stack::push(L, value.roundTrip);
        lua_setfield(L, -2, "roundTrip");
        haylen::lua::Stack::push(L, value.text);
        lua_setfield(L, -2, "text");
    }

    [[nodiscard]] static std::span<const HaylenString> readStringList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenString> items = storage.makeItems<HaylenString>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            items[position] = haylen::core::ContractValues::toC(storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)));
            lua_pop(L, 1);
        }
        return items;
    }
};

} // namespace haylen::lua::platform
