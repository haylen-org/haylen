// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `06183009d598e07602371d040de364cf0857183ac12df7f5369e3d5dc74ecb44`.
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

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static TransportProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<TransportProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual PeerClient open(PeerClient::Role role, const haylen::core::Variant& options) = 0;

  protected:
    TransportProvider() = default;

  private:
    static HaylenResult openEntry(void* self, uint32_t role, HaylenVariant options, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TransportClient::kName, "open", {}}, [&] { *result = static_cast<TransportProvider*>(self)->open(static_cast<PeerClient::Role>(role), haylen::core::ContractValues::fromC(options)).getObject(); });
    }

    [[nodiscard]] static const HaylenNetTransportTable& getTable() noexcept {
        static constexpr HaylenNetTransportTable table{.open = &TransportProvider::openEntry};
        return table;
    }
};

} // namespace haylen::net
