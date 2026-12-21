// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `db83a460653f2b386d37d643609e18a73c675083dca0bc2df9ad97b791363d03`.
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

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static NetworkProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<NetworkProvider*>(object.self) : nullptr;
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
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NetworkClient::kName, "getRequirement", {}}, [&]() noexcept { return haylen::core::ContractValues::toC(static_cast<NetworkProvider*>(self)->getRequirement()); });
    }

    [[nodiscard]] static const HaylenPlatformNetworkTable& getTable() noexcept {
        static constexpr HaylenPlatformNetworkTable table{.getRequirement = &NetworkProvider::getRequirementEntry};
        return table;
    }
};

} // namespace haylen::platform
