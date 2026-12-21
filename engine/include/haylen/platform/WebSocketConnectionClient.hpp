// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `0873a240e4489fcf4b78d2fe927ecd356969a0ce8db42e864fbf7410280b8b87`.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::platform {

// The client of the interface `haylen.platform.WebSocketConnection`, which calls the table of its provider. One connection of `haylen.platform.WebSockets`, which sends on the frame thread. The one who opened it lets it go once with `release`, which ends the connection without reporting anything more, and no call reaches it after that.
class WebSocketConnectionClient final {
  public:
    // The kind of a message.
    enum class MessageKind : std::uint32_t {
        Text,
        Binary,
    };

    static constexpr std::string_view kName = "haylen.platform.WebSocketConnection";

    WebSocketConnectionClient() = default;
    explicit WebSocketConnectionClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformWebSocketConnectionTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void send(std::span<const std::byte> data, WebSocketConnectionClient::MessageKind kind) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->send(self, haylen::core::ContractValues::toC(data), static_cast<std::uint32_t>(kind), failure.getError());
        failure.check(code, kName, "send");
    }

    void close(std::int32_t code, std::string_view reason) const noexcept {
        table->close(self, code, haylen::core::ContractValues::toC(reason));
    }

    [[nodiscard]] std::uint64_t getBufferedAmount() const noexcept {
        return table->getBufferedAmount(self);
    }

    void release() const noexcept {
        table->release(self);
    }

  private:
    const HaylenPlatformWebSocketConnectionTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::WebSocketConnectionClient::MessageKind> : EnumTable<haylen::platform::WebSocketConnectionClient::MessageKind> {
    static constexpr std::array<Entry, 2> kNames{{{"text", Value::Text}, {"binary", Value::Binary}}};
};

} // namespace haylen::core
