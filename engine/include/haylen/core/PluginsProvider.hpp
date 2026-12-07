// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `a686dbf17456887a8a95f3fcdc7c0afe96f7cc05fa5d15bd4dcaaeed63dc5bcb`.
#pragma once

#include <cstdint>

#include "haylen/contract/HaylenContract.h"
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
        return core::ContractGuard::call([&]() noexcept { return static_cast<PluginsProvider*>(self)->getCount(); });
    }

    static HaylenResult describeEntry(void* self, uint32_t index, HaylenCorePluginsInfo* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, [&] { *result = PluginsClient::Info::toC(static_cast<PluginsProvider*>(self)->describe(index)); });
    }

    [[nodiscard]] static const HaylenCorePluginsTable& getTable() noexcept {
        static constexpr HaylenCorePluginsTable table{.getCount = &PluginsProvider::getCountEntry, .describe = &PluginsProvider::describeEntry};
        return table;
    }
};

} // namespace haylen::core
