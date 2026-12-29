// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `9c3255b02a72783b609dbf93a14204b5116ad281cac178456bdd17783fe04155`.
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

namespace haylen::net {

// The client of the interface `haylen.net.Socket`, which calls the table of its provider. One TCP connection that `Sockets` opened, with TLS when its options ask for it, which carries bytes in order both ways. The one who opened it lets it go once with `release`, which ends the connection without reporting anything more, and no call reaches it after that.
class SocketClient final {
  public:
    // Where the connection is.
    enum class State : std::uint32_t {
        Connecting,
        Open,
        Closed,
    };

    // How the connection protects its bytes.
    enum class Security : std::uint32_t {
        Plain,
        Tls,
        TlsUnverified,
    };

    // What happened to the connection.
    enum class EventKind : std::uint32_t {
        Opened,
        Received,
        Ended,
        Failed,
        Closed,
    };

    // What happened to the connection, with what it carries, which stays valid while the callback runs.
    struct Event {
        static constexpr std::uint64_t kType = HAYLEN_NET_SOCKET_EVENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.Socket.Event";

        SocketClient::EventKind kind{};
        std::span<const std::byte> data{};
        FailureCode code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetSocketEvent toC(const Event& value) noexcept {
            HaylenNetSocketEvent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.data = haylen::core::ContractValues::toC(value.data);
            result.code = static_cast<std::uint32_t>(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Event fromC(const HaylenNetSocketEvent& value) noexcept {
            Event result;
            result.kind = static_cast<SocketClient::EventKind>(value.kind);
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.code = static_cast<FailureCode>(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.net.Socket";

    SocketClient() = default;
    explicit SocketClient(HaylenObject object) noexcept : table(static_cast<const HaylenNetSocketTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->getState == nullptr) {
            return "the function \"getState\"";
        }
        if (table->send == nullptr) {
            return "the function \"send\"";
        }
        if (table->shutdownSend == nullptr) {
            return "the function \"shutdownSend\"";
        }
        if (table->getBufferedAmount == nullptr) {
            return "the function \"getBufferedAmount\"";
        }
        if (table->close == nullptr) {
            return "the function \"close\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    [[nodiscard]] SocketClient::State getState() const noexcept {
        return static_cast<SocketClient::State>(table->getState(self));
    }

    void send(std::span<const std::byte> data) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->send(self, haylen::core::ContractValues::toC(data), failure.getError());
        failure.check(code, kName, "send");
    }

    void shutdownSend() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->shutdownSend(self, failure.getError());
        failure.check(code, kName, "shutdownSend");
    }

    [[nodiscard]] std::uint64_t getBufferedAmount() const noexcept {
        return table->getBufferedAmount(self);
    }

    void close() const noexcept {
        table->close(self);
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenNetSocketTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::SocketClient::State> : EnumTable<haylen::net::SocketClient::State> {
    static constexpr std::array<Entry, 3> kNames{{{"connecting", Value::Connecting}, {"open", Value::Open}, {"closed", Value::Closed}}};
};

template <> struct EnumNames<haylen::net::SocketClient::Security> : EnumTable<haylen::net::SocketClient::Security> {
    static constexpr std::array<Entry, 3> kNames{{{"plain", Value::Plain}, {"tls", Value::Tls}, {"tlsUnverified", Value::TlsUnverified}}};
};

template <> struct EnumNames<haylen::net::SocketClient::EventKind> : EnumTable<haylen::net::SocketClient::EventKind> {
    static constexpr std::array<Entry, 5> kNames{{{"opened", Value::Opened}, {"received", Value::Received}, {"ended", Value::Ended}, {"failed", Value::Failed}, {"closed", Value::Closed}}};
};

} // namespace haylen::core
