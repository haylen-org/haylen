// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `7e52e925b2f59dcd88800d56261329c1b45b39cd5ee2c418e4bbab3df63bf7db`.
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
#include "haylen/net/FailureCode.hpp"
#include "haylen/net/PeerClient.hpp"

namespace haylen::net {

// The client of the interface `haylen.net.Session`, which calls the table of its provider. A session of players that `Sessions` opened. It carries nothing until `addPeer` made its peer, which sends and receives the messages, while the session tells what a peer does not: the port, the signals, the failures and the data of the connect tokens. The one who opened it lets it go once with `release`.
class SessionClient final {
  public:
    // What the session tells besides the events of its peer.
    enum class EventKind : std::uint32_t {
        Signal,
        Failed,
        Closed,
        Reconnecting,
        Fallback,
    };

    // What happened to the session, which stays valid while the sink runs.
    struct Event {
        static constexpr std::uint64_t kType = HAYLEN_NET_SESSION_EVENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.Session.Event";

        SessionClient::EventKind kind{};
        std::uint32_t player{};
        FailureCode code{};
        std::string_view message{};
        std::string_view text{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetSessionEvent toC(const Event& value) noexcept {
            HaylenNetSessionEvent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.player = value.player;
            result.code = static_cast<std::uint32_t>(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            result.text = haylen::core::ContractValues::toC(value.text);
            return result;
        }
        [[nodiscard]] static Event fromC(const HaylenNetSessionEvent& value) noexcept {
            Event result;
            result.kind = static_cast<SessionClient::EventKind>(value.kind);
            result.player = value.player;
            result.code = static_cast<FailureCode>(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.text = haylen::core::ContractValues::fromC(value.text);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.net.Session";

    SessionClient() = default;
    explicit SessionClient(HaylenObject object) noexcept : table(static_cast<const HaylenNetSessionTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->addPeer == nullptr) {
            return "the function \"addPeer\"";
        }
        if (table->getPort == nullptr) {
            return "the function \"getPort\"";
        }
        if (table->getCertificateHash == nullptr) {
            return "the function \"getCertificateHash\"";
        }
        if (table->getTokenData == nullptr) {
            return "the function \"getTokenData\"";
        }
        if (table->connect == nullptr) {
            return "the function \"connect\"";
        }
        if (table->signal == nullptr) {
            return "the function \"signal\"";
        }
        if (table->receive == nullptr) {
            return "the function \"receive\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    [[nodiscard]] PeerClient addPeer() const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addPeer(self, &result, failure.getError());
        failure.check(code, kName, "addPeer");
        failure.requireWhole<PeerClient>(result, kName, "addPeer");
        return PeerClient(result);
    }

    [[nodiscard]] std::uint32_t getPort() const noexcept {
        return table->getPort(self);
    }

    [[nodiscard]] std::string_view getCertificateHash() const noexcept {
        return haylen::core::ContractValues::fromC(table->getCertificateHash(self));
    }

    [[nodiscard]] std::span<const std::byte> getTokenData(std::uint32_t player) const {
        HaylenBytes result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getTokenData(self, player, &result, failure.getError());
        failure.check(code, kName, "getTokenData");
        return haylen::core::ContractValues::fromC(result);
    }

    void connect(std::uint32_t player) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->connect(self, player, failure.getError());
        failure.check(code, kName, "connect");
    }

    void signal(std::uint32_t player, std::string_view text) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->signal(self, player, haylen::core::ContractValues::toC(text), failure.getError());
        failure.check(code, kName, "signal");
    }

    void receive(HaylenSink events) const noexcept {
        table->receive(self, events);
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenNetSessionTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::SessionClient::EventKind> : EnumTable<haylen::net::SessionClient::EventKind> {
    static constexpr std::array<Entry, 5> kNames{{{"signal", Value::Signal}, {"failed", Value::Failed}, {"closed", Value::Closed}, {"reconnecting", Value::Reconnecting}, {"fallback", Value::Fallback}}};
};

} // namespace haylen::core
