// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `79ab29be35849051d83afbc08ca6a04b4e4ec25fe2733d6511a1759414134e49`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/MemoryClient.hpp"

namespace haylen::core {

// The base of an implementation of `haylen.core.Memory`, whose object fills the table of the contract with the functions of the class.
class MemoryProvider {
  public:
    virtual ~MemoryProvider() = default;

    MemoryProvider(const MemoryProvider&) = delete;
    MemoryProvider& operator=(const MemoryProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] MemoryClient getClient() noexcept {
        return MemoryClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void track(HaylenName category, std::int64_t bytes) noexcept = 0;
    [[nodiscard]] virtual MemoryClient::Usage getUsage(HaylenName category) = 0;
    virtual void listUsages(HaylenSink usages) noexcept = 0;

  protected:
    MemoryProvider() = default;

  private:
    static void trackEntry(void* self, HaylenName category, int64_t bytes) noexcept {
        core::ContractGuard::call([&]() noexcept { static_cast<MemoryProvider*>(self)->track(category, bytes); });
    }

    static HaylenResult getUsageEntry(void* self, HaylenName category, HaylenCoreMemoryUsage* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, [&] { *result = MemoryClient::Usage::toC(static_cast<MemoryProvider*>(self)->getUsage(category)); });
    }

    static void listUsagesEntry(void* self, HaylenSink usages) noexcept {
        core::ContractGuard::call([&]() noexcept { static_cast<MemoryProvider*>(self)->listUsages(usages); });
    }

    [[nodiscard]] static const HaylenCoreMemoryTable& getTable() noexcept {
        static constexpr HaylenCoreMemoryTable table{.track = &MemoryProvider::trackEntry, .getUsage = &MemoryProvider::getUsageEntry, .listUsages = &MemoryProvider::listUsagesEntry};
        return table;
    }
};

} // namespace haylen::core
