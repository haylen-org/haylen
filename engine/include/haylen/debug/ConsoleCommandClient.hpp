// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `9c23e2e8ab81114fd70142a01cf124efcf2f0cb93593199554ff59f23e9563e3`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenDebug.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::debug {

// The client of the interface `haylen.debug.ConsoleCommand`, which calls the table of its provider. The handler of a command of the developer console.
class ConsoleCommandClient final {
  public:
    static constexpr std::string_view kName = "haylen.debug.ConsoleCommand";

    ConsoleCommandClient() = default;
    explicit ConsoleCommandClient(HaylenObject object) noexcept : table(static_cast<const HaylenDebugConsoleCommandTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] std::string_view run(std::string_view arguments) const {
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->run(self, haylen::core::ContractValues::toC(arguments), &result, failure.getError());
        failure.check(code, kName, "run");
        return haylen::core::ContractValues::fromC(result);
    }

  private:
    const HaylenDebugConsoleCommandTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::debug
