// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `db9f53d4cd7dc4346b666e91aad2cee85ede9feb89c7dc1330e594e224112c61`.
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
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->run(self, core::ContractValues::toC(arguments), &result, failure.getError());
        failure.check(code, kName, "run");
        return core::ContractValues::fromC(result);
    }

  private:
    const HaylenDebugConsoleCommandTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::debug
