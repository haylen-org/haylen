// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `928e7d1ca6a200fa15608e99b57a1088b9be21d178be7c0f4bc93f29ea8cb10d`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNet.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/net/PeerClient.hpp"

namespace haylen::net {

// The client of the interface `haylen.net.Transport`, which calls the table of its provider. A way to open the peers of sessions of players that a plugin adds to `Transports` under a name, such as the network of a store or the relay of a cloud service, so the code of a game opens its peer by the name of a transport and runs on whichever one the app picks.
class TransportClient final {
  public:
    static constexpr std::string_view kName = "haylen.net.Transport";

    TransportClient() = default;
    explicit TransportClient(HaylenObject object) noexcept : table(static_cast<const HaylenNetTransportTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] PeerClient open(PeerClient::Role role, const core::Variant& options) const {
        HaylenObject result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->open(self, static_cast<std::uint32_t>(role), core::ContractValues::toC(options), &result, failure.getError());
        failure.check(code, kName, "open");
        return PeerClient(result);
    }

  private:
    const HaylenNetTransportTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::net
