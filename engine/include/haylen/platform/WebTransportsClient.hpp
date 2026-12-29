// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `16e6e927ab29aaad1a5af644075397fff8ecdfa63e962ba00eb655e2cce19f20`.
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
#include "haylen/platform/WebTransportConnectionClient.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.WebTransports`, which calls the table of its provider. The WebTransport client of a platform, whose connections reach a server over HTTP/3, each one a session with any number of streams, which either side opens, and with datagrams. The WebTransport connections and sessions of the engine connect through it. The runtime of the web provides it with the WebTransport of the browser, the plugin `haylen.net.quic` of the engine provides it over QUIC on the other platforms, and a port brings its own.
class WebTransportsClient final {
  public:
    // What happened to a connection.
    enum class EventKind : std::uint32_t {
        Opened,
        StreamOpened,
        Received,
        Finished,
        Reset,
        Stopped,
        Datagram,
        Measured,
        Failed,
        Closed,
    };

    // What happened to a connection, with what it carries.
    struct Event {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_WEB_TRANSPORTS_EVENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.WebTransports.Event";

        WebTransportsClient::EventKind kind{};
        std::int64_t stream{};
        bool bidirectional{};
        std::uint32_t closeCode{};
        std::span<const std::byte> data{};
        std::uint32_t maxDatagramSize{};
        double roundTrip{};
        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformWebTransportsEvent toC(const Event& value) noexcept {
            HaylenPlatformWebTransportsEvent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.stream = value.stream;
            result.bidirectional = value.bidirectional;
            result.closeCode = value.closeCode;
            result.data = haylen::core::ContractValues::toC(value.data);
            result.maxDatagramSize = value.maxDatagramSize;
            result.roundTrip = value.roundTrip;
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Event fromC(const HaylenPlatformWebTransportsEvent& value) noexcept {
            Event result;
            result.kind = static_cast<WebTransportsClient::EventKind>(value.kind);
            result.stream = value.stream;
            result.bidirectional = value.bidirectional;
            result.closeCode = value.closeCode;
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.maxDatagramSize = value.maxDatagramSize;
            result.roundTrip = value.roundTrip;
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // A header that the request of a session carries, such as an authorization.
    struct Header {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_WEB_TRANSPORTS_HEADER_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.WebTransports.Header";

        std::string_view name{};
        std::string_view value{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformWebTransportsHeader toC(const Header& value) noexcept {
            HaylenPlatformWebTransportsHeader result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.value = haylen::core::ContractValues::toC(value.value);
            return result;
        }
        [[nodiscard]] static Header fromC(const HaylenPlatformWebTransportsHeader& value) noexcept {
            Header result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.value = haylen::core::ContractValues::fromC(value.value);
            result.next = value.header.next;
            return result;
        }
    };

    // The session to open.
    struct Request {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_WEB_TRANSPORTS_REQUEST_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.WebTransports.Request";

        std::string_view url{};
        std::span<const HaylenPlatformWebTransportsHeader> headers{};
        std::span<const HaylenString> serverCertificateHashes{};
        float keepAlive{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformWebTransportsRequest toC(const Request& value) noexcept {
            HaylenPlatformWebTransportsRequest result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.url = haylen::core::ContractValues::toC(value.url);
            result.headers = value.headers.data();
            result.headersCount = value.headers.size();
            result.serverCertificateHashes = value.serverCertificateHashes.data();
            result.serverCertificateHashesCount = value.serverCertificateHashes.size();
            result.keepAlive = value.keepAlive;
            return result;
        }
        [[nodiscard]] static Request fromC(const HaylenPlatformWebTransportsRequest& value) noexcept {
            Request result;
            result.url = haylen::core::ContractValues::fromC(value.url);
            result.headers = value.headersCount == 0 ? std::span<const HaylenPlatformWebTransportsHeader>() : std::span<const HaylenPlatformWebTransportsHeader>(value.headers, value.headersCount);
            result.serverCertificateHashes = value.serverCertificateHashesCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.serverCertificateHashes, value.serverCertificateHashesCount);
            result.keepAlive = value.keepAlive;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.WebTransports";
    static constexpr std::string_view kAbsent = "This platform has no WebTransport client, so the WebTransport connections of the engine cannot connect.";

    WebTransportsClient() = default;
    explicit WebTransportsClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformWebTransportsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] WebTransportConnectionClient open(const WebTransportsClient::Request& request, HaylenCallback events) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(events);
        });
        // clang-format on
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        const HaylenPlatformWebTransportsRequest requestValue = WebTransportsClient::Request::toC(request);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->open(self, &requestValue, events, &result, failure.getError());
        failure.check(code, kName, "open");
        failure.requireWhole<WebTransportConnectionClient>(result, kName, "open");
        return WebTransportConnectionClient(result);
    }

  private:
    const HaylenPlatformWebTransportsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::WebTransportsClient::EventKind> : EnumTable<haylen::platform::WebTransportsClient::EventKind> {
    static constexpr std::array<Entry, 10> kNames{{{"opened", Value::Opened}, {"streamOpened", Value::StreamOpened}, {"received", Value::Received}, {"finished", Value::Finished}, {"reset", Value::Reset}, {"stopped", Value::Stopped}, {"datagram", Value::Datagram}, {"measured", Value::Measured}, {"failed", Value::Failed}, {"closed", Value::Closed}}};
};

} // namespace haylen::core
