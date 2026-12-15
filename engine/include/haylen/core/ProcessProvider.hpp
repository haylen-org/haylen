// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `b0c3efcaf9c3ece3a531778e7231bbb4571f13a2d789e8781f89a08a8e78885f`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/ProcessClient.hpp"

namespace haylen::core {

// The base of an implementation of `haylen.core.Process`, whose object fills the table of the contract with the functions of the class.
class ProcessProvider {
  public:
    virtual ~ProcessProvider() = default;

    ProcessProvider(const ProcessProvider&) = delete;
    ProcessProvider& operator=(const ProcessProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void exit(std::int32_t status, std::string_view reason) = 0;
    virtual void holdEngine(std::string_view reason, HaylenOwner owner) = 0;

  protected:
    ProcessProvider() = default;

  private:
    static HaylenResult exitEntry(void* self, int32_t status, HaylenString reason, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, [&] { static_cast<ProcessProvider*>(self)->exit(status, core::ContractValues::fromC(reason)); });
    }

    static HaylenResult holdEngineEntry(void* self, HaylenString reason, HaylenOwner owner, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, [&] { static_cast<ProcessProvider*>(self)->holdEngine(core::ContractValues::fromC(reason), owner); });
    }

    [[nodiscard]] static const HaylenCoreProcessTable& getTable() noexcept {
        static constexpr HaylenCoreProcessTable table{.exit = &ProcessProvider::exitEntry, .holdEngine = &ProcessProvider::holdEngineEntry};
        return table;
    }
};

} // namespace haylen::core
