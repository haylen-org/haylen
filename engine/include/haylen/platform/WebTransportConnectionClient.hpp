// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `6c96a45a1c1d421c536efa9782d471d29ad021a7a56c3436adb894c09afb54a0`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::platform {

// The client of the interface `haylen.platform.WebTransportConnection`, which calls the table of its provider. One connection of `haylen.platform.WebTransports`, one session with its streams and its datagrams, which writes on the frame thread. The one who opened it lets it go once with `release`, also from inside its events, which closes the session without reporting anything more, so the server hears it close, and no call reaches it after that.
class WebTransportConnectionClient final {
  public:
    // A stream to open.
    struct StreamOptions {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_WEB_TRANSPORT_CONNECTION_STREAM_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.WebTransportConnection.StreamOptions";

        bool bidirectional{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformWebTransportConnectionStreamOptions toC(const StreamOptions& value) noexcept {
            HaylenPlatformWebTransportConnectionStreamOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.bidirectional = value.bidirectional;
            return result;
        }
        [[nodiscard]] static StreamOptions fromC(const HaylenPlatformWebTransportConnectionStreamOptions& value) noexcept {
            StreamOptions result;
            result.bidirectional = value.bidirectional;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.WebTransportConnection";

    WebTransportConnectionClient() = default;
    explicit WebTransportConnectionClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformWebTransportConnectionTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->openStream == nullptr) {
            return "the function \"openStream\"";
        }
        if (table->write == nullptr) {
            return "the function \"write\"";
        }
        if (table->finishStream == nullptr) {
            return "the function \"finishStream\"";
        }
        if (table->resetStream == nullptr) {
            return "the function \"resetStream\"";
        }
        if (table->sendDatagram == nullptr) {
            return "the function \"sendDatagram\"";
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

    [[nodiscard]] std::int64_t openStream(const WebTransportConnectionClient::StreamOptions& options) const {
        const HaylenPlatformWebTransportConnectionStreamOptions optionsValue = WebTransportConnectionClient::StreamOptions::toC(options);
        int64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->openStream(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "openStream");
        return result;
    }

    void write(std::int64_t stream, std::span<const std::byte> data) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->write(self, stream, haylen::core::ContractValues::toC(data), failure.getError());
        failure.check(code, kName, "write");
    }

    void finishStream(std::int64_t stream) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->finishStream(self, stream, failure.getError());
        failure.check(code, kName, "finishStream");
    }

    void resetStream(std::int64_t stream, std::uint32_t errorCode) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->resetStream(self, stream, errorCode, failure.getError());
        failure.check(code, kName, "resetStream");
    }

    void sendDatagram(std::span<const std::byte> data) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->sendDatagram(self, haylen::core::ContractValues::toC(data), failure.getError());
        failure.check(code, kName, "sendDatagram");
    }

    [[nodiscard]] std::uint64_t getBufferedAmount() const noexcept {
        return table->getBufferedAmount(self);
    }

    void close(std::uint32_t errorCode, std::string_view reason) const noexcept {
        table->close(self, errorCode, haylen::core::ContractValues::toC(reason));
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenPlatformWebTransportConnectionTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
