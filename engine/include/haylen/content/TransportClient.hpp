// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `32c4240d6917e88ee3250952dc434cc0b9978c34100502baf07f38f2a5488a5b`.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/content/TransferClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContent.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::content {

// The client of the service `haylen.content.Transport`, which calls the table of its provider. Downloads the immutable files that serve protected content, whole or by byte range, for the content manager: the built-in plugin `haylen.content.http` over HTTP, or a plugin that the app chooses in its place, such as one that downloads through the network of a store. A transport checks every response before a byte reaches the caller: its status, the range that the server sent and the length. A server may answer a range with the whole file, as a content delivery network does with a file it has not cached yet, and the transport then reports `whole` and streams the whole file.
class TransportClient final {
  public:
    // What happened to a download.
    enum class EventKind : std::uint32_t {
        Started,
        Received,
        Completed,
        Failed,
    };

    // Why a download failed.
    enum class FailureReason : std::uint32_t {
        Offline,
        Timeout,
        Cancelled,
        Network,
        Tls,
        RangeUnsupported,
        Status,
        Interrupted,
    };

    // What one download asks for.
    struct Request {
        static constexpr std::uint64_t kType = HAYLEN_CONTENT_TRANSPORT_REQUEST_TYPE;
        static constexpr std::string_view kTypeName = "haylen.content.Transport.Request";

        std::string_view url{};
        std::uint64_t offset{};
        std::uint64_t size{};
        std::uint64_t maximumSize{};
        std::uint64_t fileSize{};
        std::uint64_t held{};
        std::string_view validator{};
        std::uint64_t timeoutMilliseconds{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenContentTransportRequest toC(const Request& value) noexcept {
            HaylenContentTransportRequest result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.url = haylen::core::ContractValues::toC(value.url);
            result.offset = value.offset;
            result.size = value.size;
            result.maximumSize = value.maximumSize;
            result.fileSize = value.fileSize;
            result.held = value.held;
            result.validator = haylen::core::ContractValues::toC(value.validator);
            result.timeoutMilliseconds = value.timeoutMilliseconds;
            return result;
        }
        [[nodiscard]] static Request fromC(const HaylenContentTransportRequest& value) noexcept {
            Request result;
            result.url = haylen::core::ContractValues::fromC(value.url);
            result.offset = value.offset;
            result.size = value.size;
            result.maximumSize = value.maximumSize;
            result.fileSize = value.fileSize;
            result.held = value.held;
            result.validator = haylen::core::ContractValues::fromC(value.validator);
            result.timeoutMilliseconds = value.timeoutMilliseconds;
            result.next = value.header.next;
            return result;
        }
    };

    // What happened to a download, with what it carries.
    struct Event {
        static constexpr std::uint64_t kType = HAYLEN_CONTENT_TRANSPORT_EVENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.content.Transport.Event";

        TransportClient::EventKind kind{};
        bool resumed{};
        bool whole{};
        std::string_view validator{};
        std::uint64_t fileSize{};
        std::span<const std::byte> data{};
        TransportClient::FailureReason reason{};
        std::int32_t status{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenContentTransportEvent toC(const Event& value) noexcept {
            HaylenContentTransportEvent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.resumed = value.resumed;
            result.whole = value.whole;
            result.validator = haylen::core::ContractValues::toC(value.validator);
            result.fileSize = value.fileSize;
            result.data = haylen::core::ContractValues::toC(value.data);
            result.reason = static_cast<std::uint32_t>(value.reason);
            result.status = value.status;
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Event fromC(const HaylenContentTransportEvent& value) noexcept {
            Event result;
            result.kind = static_cast<TransportClient::EventKind>(value.kind);
            result.resumed = value.resumed;
            result.whole = value.whole;
            result.validator = haylen::core::ContractValues::fromC(value.validator);
            result.fileSize = value.fileSize;
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.reason = static_cast<TransportClient::FailureReason>(value.reason);
            result.status = value.status;
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.content.Transport";

    TransportClient() = default;
    explicit TransportClient(HaylenObject object) noexcept : table(static_cast<const HaylenContentTransportTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] TransferClient fetch(const TransportClient::Request& request, HaylenCallback events) const {
        const HaylenContentTransportRequest requestValue = TransportClient::Request::toC(request);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fetch(self, &requestValue, events, &result, failure.getError());
        failure.check(code, kName, "fetch");
        failure.requireWhole<TransferClient>(result, kName, "fetch");
        return TransferClient(result);
    }

  private:
    const HaylenContentTransportTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::content

namespace haylen::core {

template <> struct EnumNames<haylen::content::TransportClient::EventKind> : EnumTable<haylen::content::TransportClient::EventKind> {
    static constexpr std::array<Entry, 4> kNames{{{"started", Value::Started}, {"received", Value::Received}, {"completed", Value::Completed}, {"failed", Value::Failed}}};
};

template <> struct EnumNames<haylen::content::TransportClient::FailureReason> : EnumTable<haylen::content::TransportClient::FailureReason> {
    static constexpr std::array<Entry, 8> kNames{{{"offline", Value::Offline}, {"timeout", Value::Timeout}, {"cancelled", Value::Cancelled}, {"network", Value::Network}, {"tls", Value::Tls}, {"rangeUnsupported", Value::RangeUnsupported}, {"status", Value::Status}, {"interrupted", Value::Interrupted}}};
};

} // namespace haylen::core
