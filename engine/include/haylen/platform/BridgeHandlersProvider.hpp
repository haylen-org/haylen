// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `6dff314d6e04823d08a7062cc5e6111545a6e3c5fd4796d78835648cfef7ab97`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/BridgeHandlerClient.hpp"
#include "haylen/platform/BridgeHandlersClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.BridgeHandlers`, whose object fills the table of the contract with the functions of the class.
class BridgeHandlersProvider {
  public:
    virtual ~BridgeHandlersProvider() = default;

    BridgeHandlersProvider(const BridgeHandlersProvider&) = delete;
    BridgeHandlersProvider& operator=(const BridgeHandlersProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] BridgeHandlersClient getClient() noexcept {
        return BridgeHandlersClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle add(std::string_view method, BridgeHandlerClient handler, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle handler) = 0;

  protected:
    BridgeHandlersProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenString method, HaylenObject handler, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BridgeHandlersClient::kName, "add", {}}, [&] { *result = static_cast<BridgeHandlersProvider*>(self)->add(haylen::core::ContractValues::fromC(method), BridgeHandlerClient(handler), owner); });
    }

    static HaylenResult removeEntry(void* self, HaylenHandle handler, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BridgeHandlersClient::kName, "remove", {}}, [&] { static_cast<BridgeHandlersProvider*>(self)->remove(handler); });
    }

    [[nodiscard]] static const HaylenPlatformBridgeHandlersTable& getTable() noexcept {
        static constexpr HaylenPlatformBridgeHandlersTable table{.add = &BridgeHandlersProvider::addEntry, .remove = &BridgeHandlersProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::platform
