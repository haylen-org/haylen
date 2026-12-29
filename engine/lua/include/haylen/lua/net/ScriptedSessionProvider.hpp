// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `435355c3b66f8c81b9ae7151455f0dc052442dffb001255a8dc0649a7acc1ef1`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/net/ScriptedPeerProvider.hpp"
#include "haylen/net/FailureCode.hpp"
#include "haylen/net/PeerClient.hpp"
#include "haylen/net/SessionClient.hpp"
#include "haylen/net/SessionProvider.hpp"

namespace haylen::lua::net {

// The provider of the interface `haylen.net.Session` that a Lua table gives, calling the method of the table with the name of each function. A session of players that `Sessions` opened. It carries nothing until `addPeer` made its peer, which sends and receives the messages, while the session tells what a peer does not: the port, the signals, the failures and the data of the connect tokens. The one who opened it lets it go once with `release`.
class ScriptedSessionProvider final : public haylen::net::SessionProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedSessionProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.net.Session";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"addPeer", "getPort", "getCertificateHash", "getTokenData", "connect", "signal", "receive"});
    }

    [[nodiscard]] haylen::net::PeerClient addPeer() override {
        haylen::net::PeerClient result{};
        // clang-format off
        runMethod("addPeer", [&](lua_State* L) {
            callMethod(L, 0, 1);
            result = readNetPeerObject(L, -1, objects);
            haylen::lua::ContractValues::handOver(L, -1, {}, "the caller of \"addPeer\" of \"haylen.net.Session\", which the function returned it to");
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::uint32_t getPort() noexcept override {
        std::uint32_t result{};
        try {
            // clang-format off
            runMethod("getPort", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] std::string_view getCertificateHash() noexcept override {
        results.clear();
        std::string_view result{};
        try {
            // clang-format off
            runMethod("getCertificateHash", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] std::span<const std::byte> getTokenData(std::uint32_t player) override {
        results.clear();
        std::span<const std::byte> result{};
        // clang-format off
        runMethod("getTokenData", [&](lua_State* L) {
            haylen::lua::Stack::push(L, player);
            callMethod(L, 1, 1);
            result = haylen::lua::ContractValues::readBytes(L, -1, results);
        });
        // clang-format on
        return result;
    }

    void connect(std::uint32_t player) override {
        // clang-format off
        runMethod("connect", [&](lua_State* L) {
            haylen::lua::Stack::push(L, player);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void signal(std::uint32_t player, std::string_view text) override {
        // clang-format off
        runMethod("signal", [&](lua_State* L) {
            haylen::lua::Stack::push(L, player);
            haylen::lua::Stack::push(L, text);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void receive(HaylenSink events) noexcept override {
        haylen::lua::ContractValues::Lent lent;
        try {
            // clang-format off
            runMethod("receive", [&](lua_State* L) {
                haylen::lua::ContractValues::pushSink(L, events, &writeNetSessionEvent, lent);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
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

  protected:
    void unbindObjects() noexcept override {
        objects.unbindProviders();
    }

  private:
    [[nodiscard]] static haylen::net::PeerClient readNetPeerObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.net.Peer", object)) {
            return haylen::net::PeerClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::net::ScriptedPeerProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.net.Peer", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepUntilRelease(std::move(provider));
            return haylen::net::PeerClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.net.Peer");
        return haylen::net::PeerClient();
    }

    [[nodiscard]] static haylen::net::SessionClient::Event readNetSessionEvent(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::SessionClient::Event result;
        haylen::lua::ContractValues::readField(L, table, "kind", [&] { result.kind = haylen::lua::Stack::read<haylen::net::SessionClient::EventKind>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "player", [&] { result.player = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "code", [&] { result.code = haylen::lua::Stack::read<haylen::net::FailureCode>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "text", [&] { result.text = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    static void writeNetSessionEvent(lua_State* L, int index, const HaylenSink& sink) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::net::SessionClient::Event value = readNetSessionEvent(L, index, storage);
        const HaylenNetSessionEvent converted = haylen::net::SessionClient::Event::toC(value);
        sink.write(sink.user, &converted);
    }

    haylen::lua::ContractValues::Storage results;
    haylen::lua::ContractValues::Storage objects;
};

} // namespace haylen::lua::net
