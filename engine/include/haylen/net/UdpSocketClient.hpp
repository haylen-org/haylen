// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `56f01541c9f6c3737f8cca6b6605643cdbdc04aad773263e1865dfbdd66c7866`.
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

// The client of the interface `haylen.net.UdpSocket`, which calls the table of its provider. One UDP socket that `Sockets` opened, which sends datagrams to any host and receives those that reach its port. The one who opened it lets it go once with `release`, which ends the socket without reporting anything more, once the datagrams sent before left, and no call reaches it after that.
class UdpSocketClient final {
  public:
    // Where the socket is.
    enum class State : std::uint32_t {
        Binding,
        Open,
        Closed,
    };

    // What happened to the socket.
    enum class EventKind : std::uint32_t {
        Opened,
        Received,
        Failed,
        Closed,
    };

    // What happened to the socket, with what it carries, which stays valid while the callback runs.
    struct Event {
        static constexpr std::uint64_t kType = HAYLEN_NET_UDP_SOCKET_EVENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.UdpSocket.Event";

        UdpSocketClient::EventKind kind{};
        std::span<const std::byte> data{};
        std::string_view host{};
        std::uint32_t port{};
        FailureCode code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetUdpSocketEvent toC(const Event& value) noexcept {
            HaylenNetUdpSocketEvent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.data = haylen::core::ContractValues::toC(value.data);
            result.host = haylen::core::ContractValues::toC(value.host);
            result.port = value.port;
            result.code = static_cast<std::uint32_t>(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Event fromC(const HaylenNetUdpSocketEvent& value) noexcept {
            Event result;
            result.kind = static_cast<UdpSocketClient::EventKind>(value.kind);
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.host = haylen::core::ContractValues::fromC(value.host);
            result.port = value.port;
            result.code = static_cast<FailureCode>(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.net.UdpSocket";

    UdpSocketClient() = default;
    explicit UdpSocketClient(HaylenObject object) noexcept : table(static_cast<const HaylenNetUdpSocketTable*>(object.table)), self(object.self) {}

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
        if (table->getPort == nullptr) {
            return "the function \"getPort\"";
        }
        if (table->send == nullptr) {
            return "the function \"send\"";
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

    [[nodiscard]] UdpSocketClient::State getState() const noexcept {
        return static_cast<UdpSocketClient::State>(table->getState(self));
    }

    [[nodiscard]] std::uint32_t getPort() const noexcept {
        return table->getPort(self);
    }

    void send(std::string_view host, std::uint32_t port, std::span<const std::byte> data) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->send(self, haylen::core::ContractValues::toC(host), port, haylen::core::ContractValues::toC(data), failure.getError());
        failure.check(code, kName, "send");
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
    const HaylenNetUdpSocketTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::UdpSocketClient::State> : EnumTable<haylen::net::UdpSocketClient::State> {
    static constexpr std::array<Entry, 3> kNames{{{"binding", Value::Binding}, {"open", Value::Open}, {"closed", Value::Closed}}};
};

template <> struct EnumNames<haylen::net::UdpSocketClient::EventKind> : EnumTable<haylen::net::UdpSocketClient::EventKind> {
    static constexpr std::array<Entry, 4> kNames{{{"opened", Value::Opened}, {"received", Value::Received}, {"failed", Value::Failed}, {"closed", Value::Closed}}};
};

} // namespace haylen::core
