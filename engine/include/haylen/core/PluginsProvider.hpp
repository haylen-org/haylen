// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `df9405f9ac1e0c87291b7392b8b5ac068c02cd919e790dee1a7915d3bef7b9cc`.
#pragma once

#include <cstdint>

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
