// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `cb960dfc9b96989c4c7dc2f2beed9b7b91a668e6144aef97ecef958ee280bd0c`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenDebug.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/debug/DebugWindowClient.hpp"

namespace haylen::debug {

// The client of the service `haylen.debug.DebugWindows`, which calls the table of its provider. The windows of the debug tools, such as the statistics and the inspector, which show in the debug layer of the UI in the order they were added.
class DebugWindowsClient final {
  public:
    static constexpr std::string_view kName = "haylen.debug.DebugWindows";

    DebugWindowsClient() = default;
    explicit DebugWindowsClient(HaylenObject object) noexcept : table(static_cast<const HaylenDebugDebugWindowsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(DebugWindowClient window, HaylenOwner owner) const {
        HaylenHandle result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, window.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle window) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, window, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenDebugDebugWindowsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::debug
