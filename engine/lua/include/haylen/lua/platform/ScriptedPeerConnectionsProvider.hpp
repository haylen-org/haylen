// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `cdd7398f8d592089d953d2684d956124eded6c8f7163fe9dbbb53f3eb4d0ef48`.
#pragma once

#include <lua.hpp>
#include <memory>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/platform/ScriptedPeerConnectionProvider.hpp"
#include "haylen/platform/PeerConnectionClient.hpp"
#include "haylen/platform/PeerConnectionsClient.hpp"
#include "haylen/platform/PeerConnectionsProvider.hpp"

namespace haylen::lua::platform {

// The provider of the service `haylen.platform.PeerConnections` that a Lua table gives, calling the method of the table with the name of each function. The WebRTC connections of a platform, each one between this device and one other player, with three data channels: one that delivers every message once and in order, one that delivers every message once in any order and one that delivers a message at most once. Both sides make the channels themselves, so neither announces them to the other. The WebRTC sessions of the engine connect through it, and the app carries the signals of each connection to the other side, such as through its server. The runtime of the platform provides it, and a port brings its own.
class ScriptedPeerConnectionsProvider final : public haylen::platform::PeerConnectionsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedPeerConnectionsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.PeerConnections";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] haylen::platform::PeerConnectionClient open(std::string_view configuration, HaylenCallback events) override {
        haylen::platform::PeerConnectionClient result{};
        // clang-format off
        runMethod("open", [&](lua_State* L) {
            haylen::lua::Stack::push(L, configuration);
            haylen::lua::ContractValues::pushCallback(L, events, &callPlatformPeerConnectionsEvent);
            callMethod(L, 2, 1);
            result = readPlatformPeerConnectionObject(L, -1, objects);
        });
        // clang-format on
        return result;
    }

  private:
    static void callPlatformPeerConnectionsEvent(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::platform::PeerConnectionsClient::Event value = readPlatformPeerConnectionsEvent(L, index, storage);
        const HaylenPlatformPeerConnectionsEvent converted = haylen::platform::PeerConnectionsClient::Event::toC(value);
        callback.invoke(converted.header);
    }

    [[nodiscard]] static haylen::platform::PeerConnectionClient readPlatformPeerConnectionObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.platform.PeerConnection", object)) {
            return haylen::platform::PeerConnectionClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::platform::ScriptedPeerConnectionProvider>();
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::platform::PeerConnectionClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.platform.PeerConnection", true);
        return haylen::platform::PeerConnectionClient();
    }

    [[nodiscard]] static haylen::platform::PeerConnectionsClient::Event readPlatformPeerConnectionsEvent(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::PeerConnectionsClient::Event result;
        lua_getfield(L, table, "kind");
        if (!lua_isnil(L, -1)) {
            result.kind = haylen::lua::Stack::read<haylen::platform::PeerConnectionsClient::EventKind>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "channel");
        if (!lua_isnil(L, -1)) {
            result.channel = haylen::lua::Stack::read<haylen::platform::PeerConnectionClient::Channel>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "data");
        if (!lua_isnil(L, -1)) {
            result.data = haylen::lua::ContractValues::readBytes(L, -1, storage);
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
