// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `ec8e9f10c9e3a97067144f734f720ac522e4a35bdbb3259e08f7603aeade7866`.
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

// The client of the interface `haylen.platform.WebTransportConnection`, which calls the table of its provider. One connection of `haylen.platform.WebTransports`, which writes on the frame thread. The one who opened it lets it go once with `release`, which closes the session without reporting anything more, so the server hears it close, and no call reaches it after that.
class WebTransportConnectionClient final {
  public:
    // Where the bytes travel.
    enum class Stream : std::uint32_t {
        Ordered,
        Unordered,
        Datagrams,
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

    void write(WebTransportConnectionClient::Stream stream, std::span<const std::byte> data) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->write(self, static_cast<std::uint32_t>(stream), haylen::core::ContractValues::toC(data), failure.getError());
        failure.check(code, kName, "write");
    }

    void release() const noexcept {
        table->release(self);
    }

  private:
    const HaylenPlatformWebTransportConnectionTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::WebTransportConnectionClient::Stream> : EnumTable<haylen::platform::WebTransportConnectionClient::Stream> {
    static constexpr std::array<Entry, 3> kNames{{{"ordered", Value::Ordered}, {"unordered", Value::Unordered}, {"datagrams", Value::Datagrams}}};
};

} // namespace haylen::core
