// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `c69252388bc668eca8d8341bbe5550b0a308192b53aa09183701fc6a5b532fb1`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/PluginsClient.hpp"

namespace haylen::core {

// The base of an implementation of `haylen.core.Plugins`, whose object fills the table of the contract with the functions of the class.
class PluginsProvider {
  public:
    virtual ~PluginsProvider() = default;

    PluginsProvider(const PluginsProvider&) = delete;
    PluginsProvider& operator=(const PluginsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] PluginsClient getClient() noexcept {
        return PluginsClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::uint32_t getCount() noexcept = 0;
    [[nodiscard]] virtual PluginsClient::Info describe(std::uint32_t index) = 0;

  protected:
    PluginsProvider() = default;

  private:
    static uint32_t getCountEntry(void* self) noexcept {
        return core::ContractGuard::call({core::ContractChecks::Thread::Frame, PluginsClient::kName, "getCount", {}}, [&]() noexcept { return static_cast<PluginsProvider*>(self)->getCount(); });
    }

    static HaylenResult describeEntry(void* self, uint32_t index, HaylenCorePluginsInfo* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, PluginsClient::kName, "describe", {}}, [&] { *result = PluginsClient::Info::toC(static_cast<PluginsProvider*>(self)->describe(index)); });
    }

    [[nodiscard]] static const HaylenCorePluginsTable& getTable() noexcept {
        static constexpr HaylenCorePluginsTable table{.getCount = &PluginsProvider::getCountEntry, .describe = &PluginsProvider::describeEntry};
        return table;
    }
};

} // namespace haylen::core
