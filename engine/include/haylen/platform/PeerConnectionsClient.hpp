// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `1496fbc6d2f3b96a5496b15d263da96a089a9a2fef5464ff7f0801b17557c676`.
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
#include "haylen/platform/PeerConnectionClient.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.PeerConnections`, which calls the table of its provider. The WebRTC connections of a platform, each one between this device and one other player, with three data channels: one that delivers every message once and in order, one that delivers every message once in any order and one that delivers a message at most once. Both sides make the channels themselves, so neither announces them to the other. The WebRTC sessions of the engine connect through it, and the app carries the signals of each connection to the other side, such as through its server. The runtime of the web provides it with the WebRTC of the browser, the plugin `haylen.net.webrtc` of the engine provides it on the other platforms, and a port brings its own.
class PeerConnectionsClient final {
  public:
    // What happened to a connection.
    enum class EventKind : std::uint32_t {
        Signal,
        Opened,
        Received,
        Measured,
        Failed,
        Closed,
    };

    // What happened to a connection, with what it carries.
    struct Event {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_PEER_CONNECTIONS_EVENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.PeerConnections.Event";

        PeerConnectionsClient::EventKind kind{};
        PeerConnectionClient::Channel channel{};
        std::span<const std::byte> data{};
        double roundTrip{};
        std::string_view code{};
        std::string_view message{};
        std::string_view text{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformPeerConnectionsEvent toC(const Event& value) noexcept {
            HaylenPlatformPeerConnectionsEvent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.channel = static_cast<std::uint32_t>(value.channel);
            result.data = haylen::core::ContractValues::toC(value.data);
            result.roundTrip = value.roundTrip;
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            result.text = haylen::core::ContractValues::toC(value.text);
            return result;
        }
        [[nodiscard]] static Event fromC(const HaylenPlatformPeerConnectionsEvent& value) noexcept {
            Event result;
            result.kind = static_cast<PeerConnectionsClient::EventKind>(value.kind);
            result.channel = static_cast<PeerConnectionClient::Channel>(value.channel);
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.roundTrip = value.roundTrip;
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.text = haylen::core::ContractValues::fromC(value.text);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.PeerConnections";
    static constexpr std::string_view kAbsent = "This platform has no WebRTC connections, so the WebRTC sessions of the engine cannot connect.";

    PeerConnectionsClient() = default;
    explicit PeerConnectionsClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformPeerConnectionsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] PeerConnectionClient open(std::string_view configuration, HaylenCallback events) const {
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
        const HaylenResult code = table->open(self, haylen::core::ContractValues::toC(configuration), events, &result, failure.getError());
        failure.check(code, kName, "open");
        failure.requireWhole<PeerConnectionClient>(result, kName, "open");
        return PeerConnectionClient(result);
    }

  private:
    const HaylenPlatformPeerConnectionsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::PeerConnectionsClient::EventKind> : EnumTable<haylen::platform::PeerConnectionsClient::EventKind> {
    static constexpr std::array<Entry, 6> kNames{{{"signal", Value::Signal}, {"opened", Value::Opened}, {"received", Value::Received}, {"measured", Value::Measured}, {"failed", Value::Failed}, {"closed", Value::Closed}}};
};

} // namespace haylen::core
