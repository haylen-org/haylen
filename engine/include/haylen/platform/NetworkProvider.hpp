// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `d8b2a9f405cc6cc92ac20ba9bae8f434adff4433df91e1ea5a1d3b62f0e0c02f`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/NetworkClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.Network`, whose object fills the table of the contract with the functions of the class.
class NetworkProvider {
  public:
    virtual ~NetworkProvider() = default;

    NetworkProvider(const NetworkProvider&) = delete;
    NetworkProvider& operator=(const NetworkProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] NetworkClient getClient() noexcept {
        return NetworkClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::string_view getRequirement() noexcept = 0;

  protected:
    NetworkProvider() = default;

  private:
    static HaylenString getRequirementEntry(void* self) noexcept {
        return core::ContractGuard::call({core::ContractChecks::Thread::Frame, NetworkClient::kName, "getRequirement", {}}, [&]() noexcept { return core::ContractValues::toC(static_cast<NetworkProvider*>(self)->getRequirement()); });
    }

    [[nodiscard]] static const HaylenPlatformNetworkTable& getTable() noexcept {
        static constexpr HaylenPlatformNetworkTable table{.getRequirement = &NetworkProvider::getRequirementEntry};
        return table;
    }
};

} // namespace haylen::platform
