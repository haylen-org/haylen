// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `75ae5a0148366260140e11a6b3d45f74f19770c2306c7688c6f4bd95314cbddb`.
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

// The client of the interface `haylen.net.WebSocket`, which calls the table of its provider. One WebSocket that `Sockets` opened: it sends and receives whole messages, answers the pings of the server and connects again by itself when its options ask for it. The one who opened it lets it go once with `release`, which ends the connection without reporting anything more, and no call reaches it after that.
class WebSocketClient final {
  public:
    // Where the WebSocket is.
    enum class State : std::uint32_t {
        Connecting,
        Open,
        Closing,
        Closed,
        Reconnecting,
    };

    // The kind of a message.
    enum class MessageKind : std::uint32_t {
        Text,
        Binary,
    };

    // What happened to the WebSocket.
    enum class EventKind : std::uint32_t {
        Opened,
        Received,
        Failed,
        Ponged,
        Disconnected,
        Reconnecting,
        Closed,
    };

    // What happened to the WebSocket, with what it carries, which stays valid while the callback runs.
    struct Event {
        static constexpr std::uint64_t kType = HAYLEN_NET_WEB_SOCKET_EVENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.WebSocket.Event";

        WebSocketClient::EventKind kind{};
        std::span<const std::byte> data{};
        WebSocketClient::MessageKind messageKind{};
        FailureCode code{};
        std::string_view message{};
        std::int32_t closeCode{};
        std::string_view protocol{};
        std::int32_t attempt{};
        float delay{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetWebSocketEvent toC(const Event& value) noexcept {
            HaylenNetWebSocketEvent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.data = haylen::core::ContractValues::toC(value.data);
            result.messageKind = static_cast<std::uint32_t>(value.messageKind);
            result.code = static_cast<std::uint32_t>(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            result.closeCode = value.closeCode;
            result.protocol = haylen::core::ContractValues::toC(value.protocol);
            result.attempt = value.attempt;
            result.delay = value.delay;
            return result;
        }
        [[nodiscard]] static Event fromC(const HaylenNetWebSocketEvent& value) noexcept {
            Event result;
            result.kind = static_cast<WebSocketClient::EventKind>(value.kind);
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.messageKind = static_cast<WebSocketClient::MessageKind>(value.messageKind);
            result.code = static_cast<FailureCode>(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.closeCode = value.closeCode;
            result.protocol = haylen::core::ContractValues::fromC(value.protocol);
            result.attempt = value.attempt;
            result.delay = value.delay;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.net.WebSocket";

    WebSocketClient() = default;
    explicit WebSocketClient(HaylenObject object) noexcept : table(static_cast<const HaylenNetWebSocketTable*>(object.table)), self(object.self) {}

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
        if (table->ping == nullptr) {
            return "the function \"ping\"";
        }
        if (table->getRoundTrip == nullptr) {
            return "the function \"getRoundTrip\"";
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

    [[nodiscard]] WebSocketClient::State getState() const noexcept {
        return static_cast<WebSocketClient::State>(table->getState(self));
    }

    void send(std::span<const std::byte> data, WebSocketClient::MessageKind kind) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->send(self, haylen::core::ContractValues::toC(data), static_cast<std::uint32_t>(kind), failure.getError());
        failure.check(code, kName, "send");
    }

    void ping(std::span<const std::byte> payload) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->ping(self, haylen::core::ContractValues::toC(payload), failure.getError());
        failure.check(code, kName, "ping");
    }

    [[nodiscard]] double getRoundTrip() const noexcept {
        return table->getRoundTrip(self);
    }

    [[nodiscard]] std::uint64_t getBufferedAmount() const noexcept {
        return table->getBufferedAmount(self);
    }

    void close(std::int32_t closeCode, std::string_view reason) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->close(self, closeCode, haylen::core::ContractValues::toC(reason), failure.getError());
        failure.check(code, kName, "close");
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenNetWebSocketTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::WebSocketClient::State> : EnumTable<haylen::net::WebSocketClient::State> {
    static constexpr std::array<Entry, 5> kNames{{{"connecting", Value::Connecting}, {"open", Value::Open}, {"closing", Value::Closing}, {"closed", Value::Closed}, {"reconnecting", Value::Reconnecting}}};
};

template <> struct EnumNames<haylen::net::WebSocketClient::MessageKind> : EnumTable<haylen::net::WebSocketClient::MessageKind> {
    static constexpr std::array<Entry, 2> kNames{{{"text", Value::Text}, {"binary", Value::Binary}}};
};

template <> struct EnumNames<haylen::net::WebSocketClient::EventKind> : EnumTable<haylen::net::WebSocketClient::EventKind> {
    static constexpr std::array<Entry, 7> kNames{{{"opened", Value::Opened}, {"received", Value::Received}, {"failed", Value::Failed}, {"ponged", Value::Ponged}, {"disconnected", Value::Disconnected}, {"reconnecting", Value::Reconnecting}, {"closed", Value::Closed}}};
};

} // namespace haylen::core
