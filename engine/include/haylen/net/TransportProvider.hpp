// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `e464b34b956fbaabb59e4cc6ee86d326099f05568f4e41216ae33fba5f219565`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/net/PeerClient.hpp"
#include "haylen/net/TransportClient.hpp"

namespace haylen::net {

// The base of an implementation of `haylen.net.Transport`, whose object fills the table of the contract with the functions of the class.
class TransportProvider {
  public:
    virtual ~TransportProvider() = default;

    TransportProvider(const TransportProvider&) = delete;
    TransportProvider& operator=(const TransportProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] TransportClient getClient() noexcept {
        return TransportClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual PeerClient open(PeerClient::Role role, const core::Variant& options) = 0;

  protected:
    TransportProvider() = default;

  private:
    static HaylenResult openEntry(void* self, uint32_t role, HaylenVariant options, HaylenObject* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, TransportClient::kName, "open", {}}, [&] { *result = static_cast<TransportProvider*>(self)->open(static_cast<PeerClient::Role>(role), core::ContractValues::fromC(options)).getObject(); });
    }

    [[nodiscard]] static const HaylenNetTransportTable& getTable() noexcept {
        static constexpr HaylenNetTransportTable table{.open = &TransportProvider::openEntry};
        return table;
    }
};

} // namespace haylen::net
