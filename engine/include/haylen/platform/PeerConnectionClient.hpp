// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `99ea87786b62aa7683eefaa3458f22d2998805e26ead2b2b011b8b3ddc7c687e`.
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

// The client of the interface `haylen.platform.PeerConnection`, which calls the table of its provider. One connection of `haylen.platform.PeerConnections`, which signals and sends on the frame thread. The one who opened it lets it go once with `release`, which ends the connection without reporting anything more, so the other side hears it close, and no call reaches it after that.
class PeerConnectionClient final {
  public:
    // How a channel delivers its messages.
    enum class Channel : std::uint32_t {
        ReliableOrdered,
        ReliableUnordered,
        Unreliable,
    };

    static constexpr std::string_view kName = "haylen.platform.PeerConnection";

    PeerConnectionClient() = default;
    explicit PeerConnectionClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformPeerConnectionTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void offer() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->offer(self, failure.getError());
        failure.check(code, kName, "offer");
    }

    void signal(std::string_view text) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->signal(self, haylen::core::ContractValues::toC(text), failure.getError());
        failure.check(code, kName, "signal");
    }

    void send(PeerConnectionClient::Channel channel, std::span<const std::byte> data) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->send(self, static_cast<std::uint32_t>(channel), haylen::core::ContractValues::toC(data), failure.getError());
        failure.check(code, kName, "send");
    }

    void release() const noexcept {
        table->release(self);
    }

  private:
    const HaylenPlatformPeerConnectionTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::PeerConnectionClient::Channel> : EnumTable<haylen::platform::PeerConnectionClient::Channel> {
    static constexpr std::array<Entry, 3> kNames{{{"reliableOrdered", Value::ReliableOrdered}, {"reliableUnordered", Value::ReliableUnordered}, {"unreliable", Value::Unreliable}}};
};

} // namespace haylen::core
