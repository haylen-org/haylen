// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `681f7d176ca7df260445e4d143d81dfd1b51dd05038f06db93fa57b8e2bd89c5`.
#pragma once

#include <cstdint>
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
