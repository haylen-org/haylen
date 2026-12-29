// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `97819085e3bf3d5e6dc8babcafdcf9511b36349c022c1f9ce6b437abae9bcb8e`.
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

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] NetworkClient getInner() const noexcept {
        return NetworkClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::string_view getRequirement() noexcept = 0;

  protected:
    NetworkProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenString getRequirementEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NetworkClient::kName, "getRequirement", {}}, [&]() noexcept { return haylen::core::ContractValues::toC(static_cast<NetworkProvider*>(self)->getRequirement()); });
    }

    [[nodiscard]] static const HaylenPlatformNetworkTable& getTable() noexcept {
        static constexpr HaylenPlatformNetworkTable table{.getRequirement = &NetworkProvider::getRequirementEntry};
        return table;
    }
};

} // namespace haylen::platform
