// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `96d870dd6461ee7bf2caf2f737830c62d025324e6fe1649d8e9129ce532fff01`.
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
    static constexpr std::string_view kName = "haylen.platform.WebTransportConnection";

    WebTransportConnectionClient() = default;
    explicit WebTransportConnectionClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformWebTransportConnectionTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] std::int64_t openStream(bool bidirectional) const {
        int64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->openStream(self, bidirectional, &result, failure.getError());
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
        table->release(self);
    }

  private:
    const HaylenPlatformWebTransportConnectionTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
