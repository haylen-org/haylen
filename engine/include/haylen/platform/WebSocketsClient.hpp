// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `8214151ca9353b8b281f74126df3e729c3392b44e3af91aed7946fe611abbf13`.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/platform/WebSocketConnectionClient.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.WebSockets`, which calls the table of its provider. The WebSocket client of a platform whose apps open no connection of their own on the event loop of the engine, such as the page of a browser, which the WebSockets of the engine connect through instead. The runtime of the platform provides it, and a port brings its own.
class WebSocketsClient final {
  public:
    // What happened to a connection.
    enum class EventKind : std::uint32_t {
        Opened,
        Received,
        Failed,
        Closed,
    };

    // What happened to a connection, with what it carries.
    struct Event {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_WEB_SOCKETS_EVENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.WebSockets.Event";

        WebSocketsClient::EventKind kind{};
        std::span<const std::byte> data{};
        WebSocketConnectionClient::MessageKind messageKind{};
        std::int32_t closeCode{};
        std::string_view code{};
        std::string_view message{};
        std::string_view protocol{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformWebSocketsEvent toC(const Event& value) noexcept {
            HaylenPlatformWebSocketsEvent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.data = haylen::core::ContractValues::toC(value.data);
            result.messageKind = static_cast<std::uint32_t>(value.messageKind);
            result.closeCode = value.closeCode;
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            result.protocol = haylen::core::ContractValues::toC(value.protocol);
            return result;
        }
        [[nodiscard]] static Event fromC(const HaylenPlatformWebSocketsEvent& value) noexcept {
            Event result;
            result.kind = static_cast<WebSocketsClient::EventKind>(value.kind);
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.messageKind = static_cast<WebSocketConnectionClient::MessageKind>(value.messageKind);
            result.closeCode = value.closeCode;
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.protocol = haylen::core::ContractValues::fromC(value.protocol);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.WebSockets";
    static constexpr std::string_view kAbsent = "This platform runs the WebSockets of the engine on the sockets of the event loop of the engine.";

    WebSocketsClient() = default;
    explicit WebSocketsClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformWebSocketsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] WebSocketConnectionClient open(std::string_view url, std::span<const HaylenString> protocols, HaylenCallback events) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(events);
        });
        // clang-format on
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->open(self, haylen::core::ContractValues::toC(url), protocols.data(), protocols.size(), events, &result, failure.getError());
        failure.check(code, kName, "open");
        failure.requireWhole<WebSocketConnectionClient>(result, kName, "open");
        return WebSocketConnectionClient(result);
    }

  private:
    const HaylenPlatformWebSocketsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::WebSocketsClient::EventKind> : EnumTable<haylen::platform::WebSocketsClient::EventKind> {
    static constexpr std::array<Entry, 4> kNames{{{"opened", Value::Opened}, {"received", Value::Received}, {"failed", Value::Failed}, {"closed", Value::Closed}}};
};

} // namespace haylen::core
