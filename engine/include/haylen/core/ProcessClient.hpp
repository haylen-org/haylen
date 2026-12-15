// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `250265458f643d56d6c91747ee77c56c1aa8d6f32e17edc4c9d4240b60840b1d`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::core {

// The client of the service `haylen.core.Process`, which calls the table of its provider. The process that plays the apps, which outlives every engine that it makes.
class ProcessClient final {
  public:
    static constexpr std::string_view kName = "haylen.core.Process";

    ProcessClient() = default;
    explicit ProcessClient(HaylenObject object) noexcept : table(static_cast<const HaylenCoreProcessTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void exit(std::int32_t status, std::string_view reason) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->exit(self, status, core::ContractValues::toC(reason), failure.getError());
        failure.check(code, kName, "exit");
    }

    void holdEngine(std::string_view reason, HaylenOwner owner) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->holdEngine(self, core::ContractValues::toC(reason), owner, failure.getError());
        failure.check(code, kName, "holdEngine");
    }

  private:
    const HaylenCoreProcessTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::core
