// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `f939c30c758e765ca9d017dfa740babd267bf7435186a2ce00605977967fffe3`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNet.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EventsClient.hpp"
#include "haylen/core/TypeAccessorsClient.hpp"
#include "haylen/core/TypeAccessorsProvider.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/net/SocketClient.hpp"
#include "haylen/net/UdpSocketClient.hpp"
#include "haylen/net/WebSocketClient.hpp"

namespace haylen::net {

// The client of the service `haylen.net.Sockets`, which calls the table of its provider. The sockets of one engine, which plugins open too: WebSockets, TCP connections and UDP sockets, whose events arrive at the start of a frame and which end when the app stops. They connect on the event loop of the engine, or through `haylen.platform.WebSockets` and `haylen.platform.Sockets` where a platform brings its own. The page of a browser has WebSockets alone, so every TCP connection and UDP socket fails there with a sentence that says so and closes. A field of the options that is 0 or empty takes the value that its documentation names.
class SocketsClient final {
  public:
    // Whether and how a WebSocket connects again after its connection dropped or an attempt failed, until the plugin closes it.
    struct Reconnect {
        static constexpr std::uint64_t kType = HAYLEN_NET_SOCKETS_RECONNECT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.Sockets.Reconnect";

        bool enabled{};
        float initialDelay{};
        float maxDelay{};
        float multiplier{};
        float jitter{};
        std::int32_t maxAttempts{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetSocketsReconnect toC(const Reconnect& value) noexcept {
            HaylenNetSocketsReconnect result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.enabled = value.enabled;
            result.initialDelay = value.initialDelay;
            result.maxDelay = value.maxDelay;
            result.multiplier = value.multiplier;
            result.jitter = value.jitter;
            result.maxAttempts = value.maxAttempts;
            return result;
        }
        [[nodiscard]] static Reconnect fromC(const HaylenNetSocketsReconnect& value) noexcept {
            Reconnect result;
            result.enabled = value.enabled;
            result.initialDelay = value.initialDelay;
            result.maxDelay = value.maxDelay;
            result.multiplier = value.multiplier;
            result.jitter = value.jitter;
            result.maxAttempts = value.maxAttempts;
            result.next = value.header.next;
            return result;
        }
    };

    // How a WebSocket connects.
    struct WebSocketOptions {
        static constexpr std::uint64_t kType = HAYLEN_NET_SOCKETS_WEB_SOCKET_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.Sockets.WebSocketOptions";

        std::span<const HaylenString> protocols{};
        std::uint64_t maxMessageSize{};
        float connectTimeout{};
        SocketsClient::Reconnect reconnect{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetSocketsWebSocketOptions toC(const WebSocketOptions& value) noexcept {
            HaylenNetSocketsWebSocketOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.protocols = value.protocols.data();
            result.protocolsCount = value.protocols.size();
            result.maxMessageSize = value.maxMessageSize;
            result.connectTimeout = value.connectTimeout;
            result.reconnect = SocketsClient::Reconnect::toC(value.reconnect);
            return result;
        }
        [[nodiscard]] static WebSocketOptions fromC(const HaylenNetSocketsWebSocketOptions& value) noexcept {
            WebSocketOptions result;
            result.protocols = value.protocolsCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.protocols, value.protocolsCount);
            result.maxMessageSize = value.maxMessageSize;
            result.connectTimeout = value.connectTimeout;
            result.reconnect = SocketsClient::Reconnect::fromC(value.reconnect);
            result.next = value.header.next;
            return result;
        }
    };

    // How a TCP connection opens.
    struct SocketOptions {
        static constexpr std::uint64_t kType = HAYLEN_NET_SOCKETS_SOCKET_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.Sockets.SocketOptions";

        SocketClient::Security security{};
        float connectTimeout{};
        bool noDelay{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetSocketsSocketOptions toC(const SocketOptions& value) noexcept {
            HaylenNetSocketsSocketOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.security = static_cast<std::uint32_t>(value.security);
            result.connectTimeout = value.connectTimeout;
            result.noDelay = value.noDelay;
            return result;
        }
        [[nodiscard]] static SocketOptions fromC(const HaylenNetSocketsSocketOptions& value) noexcept {
            SocketOptions result;
            result.security = static_cast<SocketClient::Security>(value.security);
            result.connectTimeout = value.connectTimeout;
            result.noDelay = value.noDelay;
            result.next = value.header.next;
            return result;
        }
    };

    // Where a UDP socket receives.
    struct UdpSocketOptions {
        static constexpr std::uint64_t kType = HAYLEN_NET_SOCKETS_UDP_SOCKET_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.Sockets.UdpSocketOptions";

        std::string_view host{};
        std::uint32_t port{};
        bool broadcast{};
        std::uint32_t receiveBuffer{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetSocketsUdpSocketOptions toC(const UdpSocketOptions& value) noexcept {
            HaylenNetSocketsUdpSocketOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.host = haylen::core::ContractValues::toC(value.host);
            result.port = value.port;
            result.broadcast = value.broadcast;
            result.receiveBuffer = value.receiveBuffer;
            return result;
        }
        [[nodiscard]] static UdpSocketOptions fromC(const HaylenNetSocketsUdpSocketOptions& value) noexcept {
            UdpSocketOptions result;
            result.host = haylen::core::ContractValues::fromC(value.host);
            result.port = value.port;
            result.broadcast = value.broadcast;
            result.receiveBuffer = value.receiveBuffer;
            result.next = value.header.next;
            return result;
        }
    };

    // A WebSocket connected, at its first connection or after it reconnected.
    struct WebSocketConnected {
        static constexpr std::uint64_t kType = HAYLEN_NET_SOCKETS_WEB_SOCKET_CONNECTED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.Sockets.WebSocketConnected";

        std::string_view url{};
        std::string_view protocol{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetSocketsWebSocketConnected toC(const WebSocketConnected& value) noexcept {
            HaylenNetSocketsWebSocketConnected result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.url = haylen::core::ContractValues::toC(value.url);
            result.protocol = haylen::core::ContractValues::toC(value.protocol);
            return result;
        }
        [[nodiscard]] static WebSocketConnected fromC(const HaylenNetSocketsWebSocketConnected& value) noexcept {
            WebSocketConnected result;
            result.url = haylen::core::ContractValues::fromC(value.url);
            result.protocol = haylen::core::ContractValues::fromC(value.protocol);
            result.next = value.header.next;
            return result;
        }

        // The name of the type of the event in the type registry, by which plugins hear it and scripts hear it with a lowercase first letter.
        static constexpr std::string_view kName = "WebSocketConnected";

        // Reads the fields of the event for the type registry by their places, so the inspector, the listeners of every plugin and the scripts read it, while nothing writes it.
        class Accessors final : public haylen::core::TypeAccessorsProvider {
          public:
            [[nodiscard]] const haylen::core::Variant& read(HaylenInstance target, std::uint32_t property) override {
                const auto& event = *static_cast<const HaylenNetSocketsWebSocketConnected*>(target.pointer);
                switch (property) {
                case 0:
                    value = haylen::core::Variant::fromString(std::string(haylen::core::ContractValues::fromC(event.url)));
                    break;
                case 1:
                    value = haylen::core::Variant::fromString(std::string(haylen::core::ContractValues::fromC(event.protocol)));
                    break;
                default:
                    throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The event \"WebSocketConnected\" has no property at that place.");
                }
                return value;
            }
            void write(HaylenInstance, std::uint32_t, const haylen::core::Variant&) override {
                throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The fields of the event \"WebSocketConnected\" are read-only.");
            }
            [[nodiscard]] const haylen::core::Variant& invoke(HaylenInstance, std::uint32_t, std::span<const HaylenVariant>) override {
                throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The event \"WebSocketConnected\" has no methods.");
            }
            [[nodiscard]] bool isValid(HaylenInstance) noexcept override {
                return true;
            }

          private:
            haylen::core::Variant value;
        };

        // Registers the type of the event through `haylen.core.Types`, which its publisher does once in its start before it emits the event, and returns the id of the type, which `emit` and the listeners take.
        [[nodiscard]] static std::uint32_t addType(const haylen::core::TypesClient& types) {
            static const std::array<HaylenCoreTypesProperty, 2> properties{{
                haylen::core::TypesClient::Property::toC({.name = "url", .kind = haylen::core::TypesClient::Kind::String, .access = haylen::core::TypesClient::Access::ReadOnly}),
                haylen::core::TypesClient::Property::toC({.name = "protocol", .kind = haylen::core::TypesClient::Kind::String, .access = haylen::core::TypesClient::Access::ReadOnly}),
            }};
            static Accessors& accessors = *new Accessors();
            return types.add({.name = kName, .category = haylen::core::TypesClient::Category::Event, .properties = properties, .methods = {}}, accessors.getClient());
        }

        // Publishes the event through `haylen.core.Events` as the type that `addType` returned, on a channel or on none for an empty text, and tells whether a listener consumed it.
        [[nodiscard]] static bool emit(const haylen::core::EventsClient& events, std::uint32_t type, const WebSocketConnected& published, std::string_view channel) {
            HaylenNetSocketsWebSocketConnected form = toC(published);
            return events.emit({.type = type, .pointer = &form}, channel);
        }
    };

    // A WebSocket lost its connection, because either side closed it or the network failed.
    struct WebSocketDisconnected {
        static constexpr std::uint64_t kType = HAYLEN_NET_SOCKETS_WEB_SOCKET_DISCONNECTED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.Sockets.WebSocketDisconnected";

        std::string_view url{};
        std::int32_t code{};
        std::string_view reason{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetSocketsWebSocketDisconnected toC(const WebSocketDisconnected& value) noexcept {
            HaylenNetSocketsWebSocketDisconnected result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.url = haylen::core::ContractValues::toC(value.url);
            result.code = value.code;
            result.reason = haylen::core::ContractValues::toC(value.reason);
            return result;
        }
        [[nodiscard]] static WebSocketDisconnected fromC(const HaylenNetSocketsWebSocketDisconnected& value) noexcept {
            WebSocketDisconnected result;
            result.url = haylen::core::ContractValues::fromC(value.url);
            result.code = value.code;
            result.reason = haylen::core::ContractValues::fromC(value.reason);
            result.next = value.header.next;
            return result;
        }

        // The name of the type of the event in the type registry, by which plugins hear it and scripts hear it with a lowercase first letter.
        static constexpr std::string_view kName = "WebSocketDisconnected";

        // Reads the fields of the event for the type registry by their places, so the inspector, the listeners of every plugin and the scripts read it, while nothing writes it.
        class Accessors final : public haylen::core::TypeAccessorsProvider {
          public:
            [[nodiscard]] const haylen::core::Variant& read(HaylenInstance target, std::uint32_t property) override {
                const auto& event = *static_cast<const HaylenNetSocketsWebSocketDisconnected*>(target.pointer);
                switch (property) {
                case 0:
                    value = haylen::core::Variant::fromString(std::string(haylen::core::ContractValues::fromC(event.url)));
                    break;
                case 1:
                    value = haylen::core::Variant::fromInteger(static_cast<std::int64_t>(event.code));
                    break;
                case 2:
                    value = haylen::core::Variant::fromString(std::string(haylen::core::ContractValues::fromC(event.reason)));
                    break;
                default:
                    throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The event \"WebSocketDisconnected\" has no property at that place.");
                }
                return value;
            }
            void write(HaylenInstance, std::uint32_t, const haylen::core::Variant&) override {
                throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The fields of the event \"WebSocketDisconnected\" are read-only.");
            }
            [[nodiscard]] const haylen::core::Variant& invoke(HaylenInstance, std::uint32_t, std::span<const HaylenVariant>) override {
                throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The event \"WebSocketDisconnected\" has no methods.");
            }
            [[nodiscard]] bool isValid(HaylenInstance) noexcept override {
                return true;
            }

          private:
            haylen::core::Variant value;
        };

        // Registers the type of the event through `haylen.core.Types`, which its publisher does once in its start before it emits the event, and returns the id of the type, which `emit` and the listeners take.
        [[nodiscard]] static std::uint32_t addType(const haylen::core::TypesClient& types) {
            static const std::array<HaylenCoreTypesProperty, 3> properties{{
                haylen::core::TypesClient::Property::toC({.name = "url", .kind = haylen::core::TypesClient::Kind::String, .access = haylen::core::TypesClient::Access::ReadOnly}),
                haylen::core::TypesClient::Property::toC({.name = "code", .kind = haylen::core::TypesClient::Kind::Integer, .access = haylen::core::TypesClient::Access::ReadOnly}),
                haylen::core::TypesClient::Property::toC({.name = "reason", .kind = haylen::core::TypesClient::Kind::String, .access = haylen::core::TypesClient::Access::ReadOnly}),
            }};
            static Accessors& accessors = *new Accessors();
            return types.add({.name = kName, .category = haylen::core::TypesClient::Category::Event, .properties = properties, .methods = {}}, accessors.getClient());
        }

        // Publishes the event through `haylen.core.Events` as the type that `addType` returned, on a channel or on none for an empty text, and tells whether a listener consumed it.
        [[nodiscard]] static bool emit(const haylen::core::EventsClient& events, std::uint32_t type, const WebSocketDisconnected& published, std::string_view channel) {
            HaylenNetSocketsWebSocketDisconnected form = toC(published);
            return events.emit({.type = type, .pointer = &form}, channel);
        }
    };

    // A WebSocket that reconnects waits before its next attempt.
    struct WebSocketReconnecting {
        static constexpr std::uint64_t kType = HAYLEN_NET_SOCKETS_WEB_SOCKET_RECONNECTING_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.Sockets.WebSocketReconnecting";

        std::string_view url{};
        std::int32_t attempt{};
        float delay{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetSocketsWebSocketReconnecting toC(const WebSocketReconnecting& value) noexcept {
            HaylenNetSocketsWebSocketReconnecting result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.url = haylen::core::ContractValues::toC(value.url);
            result.attempt = value.attempt;
            result.delay = value.delay;
            return result;
        }
        [[nodiscard]] static WebSocketReconnecting fromC(const HaylenNetSocketsWebSocketReconnecting& value) noexcept {
            WebSocketReconnecting result;
            result.url = haylen::core::ContractValues::fromC(value.url);
            result.attempt = value.attempt;
            result.delay = value.delay;
            result.next = value.header.next;
            return result;
        }

        // The name of the type of the event in the type registry, by which plugins hear it and scripts hear it with a lowercase first letter.
        static constexpr std::string_view kName = "WebSocketReconnecting";

        // Reads the fields of the event for the type registry by their places, so the inspector, the listeners of every plugin and the scripts read it, while nothing writes it.
        class Accessors final : public haylen::core::TypeAccessorsProvider {
          public:
            [[nodiscard]] const haylen::core::Variant& read(HaylenInstance target, std::uint32_t property) override {
                const auto& event = *static_cast<const HaylenNetSocketsWebSocketReconnecting*>(target.pointer);
                switch (property) {
                case 0:
                    value = haylen::core::Variant::fromString(std::string(haylen::core::ContractValues::fromC(event.url)));
                    break;
                case 1:
                    value = haylen::core::Variant::fromInteger(static_cast<std::int64_t>(event.attempt));
                    break;
                case 2:
                    value = haylen::core::Variant::fromNumber(event.delay);
                    break;
                default:
                    throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The event \"WebSocketReconnecting\" has no property at that place.");
                }
                return value;
            }
            void write(HaylenInstance, std::uint32_t, const haylen::core::Variant&) override {
                throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The fields of the event \"WebSocketReconnecting\" are read-only.");
            }
            [[nodiscard]] const haylen::core::Variant& invoke(HaylenInstance, std::uint32_t, std::span<const HaylenVariant>) override {
                throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The event \"WebSocketReconnecting\" has no methods.");
            }
            [[nodiscard]] bool isValid(HaylenInstance) noexcept override {
                return true;
            }

          private:
            haylen::core::Variant value;
        };

        // Registers the type of the event through `haylen.core.Types`, which its publisher does once in its start before it emits the event, and returns the id of the type, which `emit` and the listeners take.
        [[nodiscard]] static std::uint32_t addType(const haylen::core::TypesClient& types) {
            static const std::array<HaylenCoreTypesProperty, 3> properties{{
                haylen::core::TypesClient::Property::toC({.name = "url", .kind = haylen::core::TypesClient::Kind::String, .access = haylen::core::TypesClient::Access::ReadOnly}),
                haylen::core::TypesClient::Property::toC({.name = "attempt", .kind = haylen::core::TypesClient::Kind::Integer, .access = haylen::core::TypesClient::Access::ReadOnly}),
                haylen::core::TypesClient::Property::toC({.name = "delay", .kind = haylen::core::TypesClient::Kind::Number, .access = haylen::core::TypesClient::Access::ReadOnly}),
            }};
            static Accessors& accessors = *new Accessors();
            return types.add({.name = kName, .category = haylen::core::TypesClient::Category::Event, .properties = properties, .methods = {}}, accessors.getClient());
        }

        // Publishes the event through `haylen.core.Events` as the type that `addType` returned, on a channel or on none for an empty text, and tells whether a listener consumed it.
        [[nodiscard]] static bool emit(const haylen::core::EventsClient& events, std::uint32_t type, const WebSocketReconnecting& published, std::string_view channel) {
            HaylenNetSocketsWebSocketReconnecting form = toC(published);
            return events.emit({.type = type, .pointer = &form}, channel);
        }
    };

    static constexpr std::string_view kName = "haylen.net.Sockets";

    SocketsClient() = default;
    explicit SocketsClient(HaylenObject object) noexcept : table(static_cast<const HaylenNetSocketsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] WebSocketClient connectWebSocket(std::string_view url, const SocketsClient::WebSocketOptions& options, HaylenCallback events) const {
        const HaylenNetSocketsWebSocketOptions optionsValue = SocketsClient::WebSocketOptions::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->connectWebSocket(self, haylen::core::ContractValues::toC(url), &optionsValue, events, &result, failure.getError());
        failure.check(code, kName, "connectWebSocket");
        failure.requireWhole<WebSocketClient>(result, kName, "connectWebSocket");
        return WebSocketClient(result);
    }

    [[nodiscard]] SocketClient connectSocket(std::string_view host, std::uint32_t port, const SocketsClient::SocketOptions& options, HaylenCallback events) const {
        const HaylenNetSocketsSocketOptions optionsValue = SocketsClient::SocketOptions::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->connectSocket(self, haylen::core::ContractValues::toC(host), port, &optionsValue, events, &result, failure.getError());
        failure.check(code, kName, "connectSocket");
        failure.requireWhole<SocketClient>(result, kName, "connectSocket");
        return SocketClient(result);
    }

    [[nodiscard]] UdpSocketClient openUdpSocket(const SocketsClient::UdpSocketOptions& options, HaylenCallback events) const {
        const HaylenNetSocketsUdpSocketOptions optionsValue = SocketsClient::UdpSocketOptions::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->openUdpSocket(self, &optionsValue, events, &result, failure.getError());
        failure.check(code, kName, "openUdpSocket");
        failure.requireWhole<UdpSocketClient>(result, kName, "openUdpSocket");
        return UdpSocketClient(result);
    }

    [[nodiscard]] std::uint64_t getOpenSocketCount() const noexcept {
        return table->getOpenSocketCount(self);
    }

  private:
    const HaylenNetSocketsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::net
