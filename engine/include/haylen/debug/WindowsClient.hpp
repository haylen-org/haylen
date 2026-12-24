// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `b11ed7a4ea583e9fd769033759bf238b9a40ee7266ddf60d7f3cdd00c48b4a61`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenDebug.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/debug/WindowClient.hpp"

namespace haylen::debug {

// The client of the service `haylen.debug.Windows`, which calls the table of its provider. The windows of the debug tools, such as the statistics and the inspector, which show in the debug layer of the UI in the order they were added.
class WindowsClient final {
  public:
    static constexpr std::string_view kName = "haylen.debug.Windows";

    WindowsClient() = default;
    explicit WindowsClient(HaylenObject object) noexcept : table(static_cast<const HaylenDebugWindowsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(WindowClient window, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, window.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle window) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, window, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenDebugWindowsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::debug
