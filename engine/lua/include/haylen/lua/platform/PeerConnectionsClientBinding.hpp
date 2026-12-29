// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `399b0a2389803462691a46ae185bbc9dda3fb6084b11af7508f4af34f49321dc`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/PeerConnectionsClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.PeerConnections` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The WebRTC connections of a platform, each one between this device and one other player, with three data channels: one that delivers every message once and in order, one that delivers every message once in any order and one that delivers a message at most once. Both sides make the channels themselves, so neither announces them to the other. The WebRTC sessions of the engine connect through it, and the app carries the signals of each connection to the other side, such as through its server. The runtime of the web provides it with the WebRTC of the browser, the plugin `haylen.net.webrtc` of the engine provides it on the other platforms, and a port brings its own.
class PeerConnectionsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.PeerConnections";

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
            const haylen::platform::PeerConnectionsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto configuration = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto events = haylen::lua::ContractValues::readCallback(L, 3, &pushCPlatformPeerConnectionsEvent, storage);
            storage.handCallbacks();
            const auto result = client.open(configuration, events);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.platform.PeerConnection");
            return 1;
        });
        // clang-format on
    }

    static void pushCPlatformPeerConnectionsEvent(lua_State* L, const void* value) {
        pushPlatformPeerConnectionsEvent(L, haylen::core::ContractStruct::read<haylen::platform::PeerConnectionsClient::Event>(value));
    }

    static void pushPlatformPeerConnectionsEvent(lua_State* L, const haylen::platform::PeerConnectionsClient::Event& value) {
        lua_createtable(L, 0, 7);
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::Stack::push(L, value.channel);
        lua_setfield(L, -2, "channel");
        haylen::lua::ContractValues::pushBytes(L, value.data);
        lua_setfield(L, -2, "data");
        haylen::lua::Stack::push(L, value.roundTrip);
        lua_setfield(L, -2, "roundTrip");
        haylen::lua::Stack::push(L, value.code);
        lua_setfield(L, -2, "code");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
        haylen::lua::Stack::push(L, value.text);
        lua_setfield(L, -2, "text");
    }
};

} // namespace haylen::lua::platform
