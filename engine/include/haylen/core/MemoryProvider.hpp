// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `ad19816b2e427d876d80e3f6f8e5e9c98f232e996761ea178f3b67ddda82117d`.
#pragma once

#include <cstdint>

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

    virtual void track(HaylenName category, std::int64_t bytes) noexcept = 0;
    [[nodiscard]] virtual MemoryClient::Usage getUsage(HaylenName category) = 0;

  protected:
    MemoryProvider() = default;

  private:
    static void trackEntry(void* self, HaylenName category, int64_t bytes) noexcept {
        core::ContractGuard::call([&]() noexcept { static_cast<MemoryProvider*>(self)->track(category, bytes); });
    }

    static HaylenResult getUsageEntry(void* self, HaylenName category, HaylenCoreMemoryUsage* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, [&] { *result = MemoryClient::Usage::toC(static_cast<MemoryProvider*>(self)->getUsage(category)); });
    }

    [[nodiscard]] static const HaylenCoreMemoryTable& getTable() noexcept {
        static constexpr HaylenCoreMemoryTable table{.track = &MemoryProvider::trackEntry, .getUsage = &MemoryProvider::getUsageEntry};
        return table;
    }
};

} // namespace haylen::core
