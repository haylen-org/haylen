// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `955311d6f9864c7d9b5936fc08265365adbc0b1a6f93c36cce3e82e93d6fea97`.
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

namespace haylen::net {

// The client of the service `haylen.net.Sockets`, which calls the table of its provider. The sockets of one engine, which the plugin keeps alive until they close and closes when the app stops.
class SocketsClient final {
  public:
    // A WebSocket connected, at its first connection or after it reconnected.
    struct WebSocketConnected {
        std::string_view url{};
        std::string_view protocol{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetSocketsWebSocketConnected toC(const WebSocketConnected& value) noexcept {
            HaylenNetSocketsWebSocketConnected result{};
            result.header.type = HAYLEN_NET_SOCKETS_WEB_SOCKET_CONNECTED_TYPE;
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
        std::string_view url{};
        std::int32_t code{};
        std::string_view reason{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetSocketsWebSocketDisconnected toC(const WebSocketDisconnected& value) noexcept {
            HaylenNetSocketsWebSocketDisconnected result{};
            result.header.type = HAYLEN_NET_SOCKETS_WEB_SOCKET_DISCONNECTED_TYPE;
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
        std::string_view url{};
        std::int32_t attempt{};
        float delay{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetSocketsWebSocketReconnecting toC(const WebSocketReconnecting& value) noexcept {
            HaylenNetSocketsWebSocketReconnecting result{};
            result.header.type = HAYLEN_NET_SOCKETS_WEB_SOCKET_RECONNECTING_TYPE;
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

    [[nodiscard]] std::uint64_t getOpenSocketCount() const noexcept {
        return table->getOpenSocketCount(self);
    }

  private:
    const HaylenNetSocketsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::net
