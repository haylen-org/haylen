// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `41ef31e872e12f9f29e9ae500b06cb4f77d33858373e59e3de1414ccb7aedbf4`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/net/PeerClient.hpp"

namespace haylen::lua::net {

// The client of the interface `haylen.net.Peer` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The connection of one player to a session of players, which matchmaking and the network models use without knowing what carries the bytes: a server with its clients, or members that all reach each other. Every transport of the engine and of plugins implements it on the frame thread. The one who holds the peer lets it go once with `release`, which leaves the session, and no call reaches it after that.
class PeerClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.net.Peer";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 9> methods{{
            {"getLocalPlayer", &getLocalPlayer},
            {"getRole", &getRole},
            {"getMaxMessageSize", &getMaxMessageSize},
            {"send", &send},
            {"receive", &receive},
            {"getStats", &getStats},
            {"disconnect", &disconnect},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getLocalPlayer(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::PeerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getLocalPlayer();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getRole(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::PeerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getRole();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getMaxMessageSize(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::PeerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto channel = haylen::lua::Stack::read<haylen::net::PeerClient::Channel>(L, 2);
            const auto result = client.getMaxMessageSize(channel);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int send(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::PeerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto player = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto channel = haylen::lua::Stack::read<haylen::net::PeerClient::Channel>(L, 3);
            const auto data = haylen::lua::ContractValues::readBytes(L, 4, storage);
            client.send(player, channel, data);
            return 0;
        });
        // clang-format on
    }

    static int receive(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::PeerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto events = haylen::lua::ContractValues::readSink(L, 2, &pushCNetPeerEvent, storage);
            client.receive(events);
            return 0;
        });
        // clang-format on
    }

    static int getStats(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::PeerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto player = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto result = client.getStats(player);
            pushNetPeerStats(L, result);
            return 1;
        });
        // clang-format on
    }

    static int disconnect(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::PeerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto player = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            client.disconnect(player);
            return 0;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::PeerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            haylen::lua::ContractValues::endObject(L, 1);
            return 0;
        });
        // clang-format on
    }

    static void pushCNetPeerEvent(lua_State* L, const void* value) {
        pushNetPeerEvent(L, haylen::core::ContractStruct::read<haylen::net::PeerClient::Event>(value));
    }

    static void pushNetPeerEvent(lua_State* L, const haylen::net::PeerClient::Event& value) {
        lua_createtable(L, 0, 7);
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::Stack::push(L, value.player);
        lua_setfield(L, -2, "player");
        haylen::lua::Stack::push(L, value.channel);
        lua_setfield(L, -2, "channel");
        haylen::lua::ContractValues::pushBytes(L, value.data);
        lua_setfield(L, -2, "data");
        haylen::lua::Stack::push(L, value.address);
        lua_setfield(L, -2, "address");
        haylen::lua::Stack::push(L, value.mayReturn);
        lua_setfield(L, -2, "mayReturn");
        haylen::lua::Stack::push(L, value.returned);
        lua_setfield(L, -2, "returned");
    }

    static void pushNetPeerStats(lua_State* L, const haylen::net::PeerClient::Stats& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.roundTrip);
        lua_setfield(L, -2, "roundTrip");
        haylen::lua::Stack::push(L, value.loss);
        lua_setfield(L, -2, "loss");
        haylen::lua::Stack::push(L, value.sentBytes);
        lua_setfield(L, -2, "sentBytes");
        haylen::lua::Stack::push(L, value.receivedBytes);
        lua_setfield(L, -2, "receivedBytes");
        haylen::lua::Stack::push(L, value.relayed);
        lua_setfield(L, -2, "relayed");
    }
};

} // namespace haylen::lua::net
