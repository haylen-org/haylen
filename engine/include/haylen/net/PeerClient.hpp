// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `5aa2d93b37d4c08e977e8bbb7d4ae375fbc3ca677b5f19b377b994a7e906a1d7`.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNet.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::net {

// The client of the interface `haylen.net.Peer`, which calls the table of its provider. The connection of one player to a session of players, which matchmaking and the network models use without knowing what carries the bytes: a server with its clients, or members that all reach each other. Every transport of the engine and of plugins implements it on the frame thread. The one who holds the peer lets it go once with `release`, which leaves the session, and no call reaches it after that.
class PeerClient final {
  public:
    // The place of a peer in its session.
    enum class Role : std::uint32_t {
        Server,
        Client,
        Member,
    };

    // How a channel delivers its messages.
    enum class Channel : std::uint32_t {
        ReliableOrdered,
        ReliableUnordered,
        Unreliable,
    };

    // What happened in the session.
    enum class EventKind : std::uint32_t {
        Joined,
        Left,
        Received,
    };

    // What happened in the session, with what it carries.
    struct Event {
        static constexpr std::uint64_t kType = HAYLEN_NET_PEER_EVENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.Peer.Event";

        PeerClient::EventKind kind{};
        std::uint32_t player{};
        PeerClient::Channel channel{};
        std::span<const std::byte> data{};
        std::string_view address{};
        bool mayReturn{};
        bool returned{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetPeerEvent toC(const Event& value) noexcept {
            HaylenNetPeerEvent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.player = value.player;
            result.channel = static_cast<std::uint32_t>(value.channel);
            result.data = haylen::core::ContractValues::toC(value.data);
            result.address = haylen::core::ContractValues::toC(value.address);
            result.mayReturn = value.mayReturn;
            result.returned = value.returned;
            return result;
        }
        [[nodiscard]] static Event fromC(const HaylenNetPeerEvent& value) noexcept {
            Event result;
            result.kind = static_cast<PeerClient::EventKind>(value.kind);
            result.player = value.player;
            result.channel = static_cast<PeerClient::Channel>(value.channel);
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.address = haylen::core::ContractValues::fromC(value.address);
            result.mayReturn = value.mayReturn;
            result.returned = value.returned;
            result.next = value.header.next;
            return result;
        }
    };

    // How the connection to a player performs.
    struct Stats {
        static constexpr std::uint64_t kType = HAYLEN_NET_PEER_STATS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.Peer.Stats";

        double roundTrip{};
        float loss{};
        std::uint64_t sentBytes{};
        std::uint64_t receivedBytes{};
        bool relayed{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetPeerStats toC(const Stats& value) noexcept {
            HaylenNetPeerStats result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.roundTrip = value.roundTrip;
            result.loss = value.loss;
            result.sentBytes = value.sentBytes;
            result.receivedBytes = value.receivedBytes;
            result.relayed = value.relayed;
            return result;
        }
        [[nodiscard]] static Stats fromC(const HaylenNetPeerStats& value) noexcept {
            Stats result;
            result.roundTrip = value.roundTrip;
            result.loss = value.loss;
            result.sentBytes = value.sentBytes;
            result.receivedBytes = value.receivedBytes;
            result.relayed = value.relayed;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.net.Peer";

    PeerClient() = default;
    explicit PeerClient(HaylenObject object) noexcept : table(static_cast<const HaylenNetPeerTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->getLocalPlayer == nullptr) {
            return "the function \"getLocalPlayer\"";
        }
        if (table->getRole == nullptr) {
            return "the function \"getRole\"";
        }
        if (table->getMaxMessageSize == nullptr) {
            return "the function \"getMaxMessageSize\"";
        }
        if (table->send == nullptr) {
            return "the function \"send\"";
        }
        if (table->receive == nullptr) {
            return "the function \"receive\"";
        }
        if (table->getStats == nullptr) {
            return "the function \"getStats\"";
        }
        if (table->disconnect == nullptr) {
            return "the function \"disconnect\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    [[nodiscard]] std::uint32_t getLocalPlayer() const noexcept {
        return table->getLocalPlayer(self);
    }

    [[nodiscard]] PeerClient::Role getRole() const noexcept {
        return static_cast<PeerClient::Role>(table->getRole(self));
    }

    [[nodiscard]] std::uint64_t getMaxMessageSize(PeerClient::Channel channel) const noexcept {
        return table->getMaxMessageSize(self, static_cast<std::uint32_t>(channel));
    }

    void send(std::uint32_t player, PeerClient::Channel channel, std::span<const std::byte> data) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->send(self, player, static_cast<std::uint32_t>(channel), haylen::core::ContractValues::toC(data), failure.getError());
        failure.check(code, kName, "send");
    }

    void receive(HaylenSink events) const noexcept {
        table->receive(self, events);
    }

    [[nodiscard]] PeerClient::Stats getStats(std::uint32_t player) const {
        HaylenNetPeerStats result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getStats(self, player, &result, failure.getError());
        failure.check(code, kName, "getStats");
        return PeerClient::Stats::fromC(result);
    }

    void disconnect(std::uint32_t player) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->disconnect(self, player, failure.getError());
        failure.check(code, kName, "disconnect");
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenNetPeerTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::PeerClient::Role> : EnumTable<haylen::net::PeerClient::Role> {
    static constexpr std::array<Entry, 3> kNames{{{"server", Value::Server}, {"client", Value::Client}, {"member", Value::Member}}};
};

template <> struct EnumNames<haylen::net::PeerClient::Channel> : EnumTable<haylen::net::PeerClient::Channel> {
    static constexpr std::array<Entry, 3> kNames{{{"reliableOrdered", Value::ReliableOrdered}, {"reliableUnordered", Value::ReliableUnordered}, {"unreliable", Value::Unreliable}}};
};

template <> struct EnumNames<haylen::net::PeerClient::EventKind> : EnumTable<haylen::net::PeerClient::EventKind> {
    static constexpr std::array<Entry, 3> kNames{{{"joined", Value::Joined}, {"left", Value::Left}, {"received", Value::Received}}};
};

} // namespace haylen::core
