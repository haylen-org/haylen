// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `c19f2cb5a9ad7bd67aa939138143a2132f108e3d8efbfd63a3b3535174a63eac`.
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

// The client of the interface `haylen.platform.SocketConnection`, which calls the table of its provider. One TCP connection of `haylen.platform.Sockets`, which sends on the frame thread. The one who opened it lets it go once with `release`, which ends the connection without reporting anything more, and no call reaches it after that.
class SocketConnectionClient final {
  public:
    static constexpr std::string_view kName = "haylen.platform.SocketConnection";

    SocketConnectionClient() = default;
    explicit SocketConnectionClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformSocketConnectionTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->send == nullptr) {
            return "the function \"send\"";
        }
        if (table->shutdownSend == nullptr) {
            return "the function \"shutdownSend\"";
        }
        if (table->close == nullptr) {
            return "the function \"close\"";
        }
        if (table->getBufferedAmount == nullptr) {
            return "the function \"getBufferedAmount\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    void send(std::span<const std::byte> data) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->send(self, haylen::core::ContractValues::toC(data), failure.getError());
        failure.check(code, kName, "send");
    }

    void shutdownSend() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->shutdownSend(self, failure.getError());
        failure.check(code, kName, "shutdownSend");
    }

    void close() const noexcept {
        table->close(self);
    }

    [[nodiscard]] std::uint64_t getBufferedAmount() const noexcept {
        return table->getBufferedAmount(self);
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenPlatformSocketConnectionTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
