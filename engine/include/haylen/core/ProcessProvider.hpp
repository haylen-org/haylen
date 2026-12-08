// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `129351f6fa3028f26028df3eee9b25313a0965bce7def11d3183ef7e9ebf4df4`.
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

  protected:
    ProcessProvider() = default;

  private:
    static HaylenResult exitEntry(void* self, int32_t status, HaylenString reason, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, [&] { static_cast<ProcessProvider*>(self)->exit(status, core::ContractValues::fromC(reason)); });
    }

    [[nodiscard]] static const HaylenCoreProcessTable& getTable() noexcept {
        static constexpr HaylenCoreProcessTable table{.exit = &ProcessProvider::exitEntry};
        return table;
    }
};

} // namespace haylen::core
