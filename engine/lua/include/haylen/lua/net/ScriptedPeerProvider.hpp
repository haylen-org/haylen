// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `38d090bbceafc34a573be0a56049c2c909748cead7f08552460913eecefae48e`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/net/PeerClient.hpp"
#include "haylen/net/PeerProvider.hpp"

namespace haylen::lua::net {

// The provider of the interface `haylen.net.Peer` that a Lua table gives, calling the method of the table with the name of each function. The connection of one player to a session of players, which matchmaking and the network models use without knowing what carries the bytes: a server with its clients, or members that all reach each other. Every transport of the engine and of plugins implements it on the frame thread. The one who holds the peer lets it go once with `release`, which leaves the session, and no call reaches it after that.
class ScriptedPeerProvider final : public haylen::net::PeerProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedPeerProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.net.Peer";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"getLocalPlayer", "getRole", "getMaxMessageSize", "send", "receive", "getStats", "disconnect"});
    }

    [[nodiscard]] std::uint32_t getLocalPlayer() noexcept override {
        std::uint32_t result{};
        try {
            // clang-format off
            runMethod("getLocalPlayer", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] haylen::net::PeerClient::Role getRole() noexcept override {
        haylen::net::PeerClient::Role result{};
        try {
            // clang-format off
            runMethod("getRole", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<haylen::net::PeerClient::Role>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] std::uint64_t getMaxMessageSize(haylen::net::PeerClient::Channel channel) noexcept override {
        std::uint64_t result{};
        try {
            // clang-format off
            runMethod("getMaxMessageSize", [&](lua_State* L) {
                haylen::lua::Stack::push(L, channel);
                callMethod(L, 1, 1);
                result = haylen::lua::Stack::read<std::uint64_t>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void send(std::uint32_t player, haylen::net::PeerClient::Channel channel, std::span<const std::byte> data) override {
        // clang-format off
        runMethod("send", [&](lua_State* L) {
            haylen::lua::Stack::push(L, player);
            haylen::lua::Stack::push(L, channel);
            haylen::lua::ContractValues::pushBytes(L, data);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    void receive(HaylenSink events) noexcept override {
        haylen::lua::ContractValues::Lent lent;
        try {
            // clang-format off
            runMethod("receive", [&](lua_State* L) {
                haylen::lua::ContractValues::pushSink(L, events, &writeNetPeerEvent, lent);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    [[nodiscard]] haylen::net::PeerClient::Stats getStats(std::uint32_t player) override {
        haylen::net::PeerClient::Stats result{};
        // clang-format off
        runMethod("getStats", [&](lua_State* L) {
            haylen::lua::Stack::push(L, player);
            callMethod(L, 1, 1);
            result = readNetPeerStats(L, -1);
        });
        // clang-format on
        return result;
    }

    void disconnect(std::uint32_t player) override {
        // clang-format off
        runMethod("disconnect", [&](lua_State* L) {
            haylen::lua::Stack::push(L, player);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void release() noexcept override {
        if (isBound()) {
            try {
                // clang-format off
                static_cast<void>(tryMethod("release", [&](lua_State* L) {
                    callMethod(L, 0, 0);
                }));
                // clang-format on
            } catch (const std::exception& failure) {
                reportFailure(failure);
            }
        }
        finish();
    }

  private:
    [[nodiscard]] static haylen::net::PeerClient::Event readNetPeerEvent(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::PeerClient::Event result;
        haylen::lua::ContractValues::readField(L, table, "kind", [&] { result.kind = haylen::lua::Stack::read<haylen::net::PeerClient::EventKind>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "player", [&] { result.player = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "channel", [&] { result.channel = haylen::lua::Stack::read<haylen::net::PeerClient::Channel>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "data", [&] { result.data = haylen::lua::ContractValues::readBytes(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "address", [&] { result.address = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "mayReturn", [&] { result.mayReturn = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "returned", [&] { result.returned = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::net::PeerClient::Stats readNetPeerStats(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::PeerClient::Stats result;
        haylen::lua::ContractValues::readField(L, table, "roundTrip", [&] { result.roundTrip = haylen::lua::Stack::read<double>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "loss", [&] { result.loss = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "sentBytes", [&] { result.sentBytes = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "receivedBytes", [&] { result.receivedBytes = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "relayed", [&] { result.relayed = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }

    static void writeNetPeerEvent(lua_State* L, int index, const HaylenSink& sink) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::net::PeerClient::Event value = readNetPeerEvent(L, index, storage);
        const HaylenNetPeerEvent converted = haylen::net::PeerClient::Event::toC(value);
        sink.write(sink.user, &converted);
    }
};

} // namespace haylen::lua::net
