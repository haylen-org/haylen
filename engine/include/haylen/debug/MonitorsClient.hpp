// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `0e03c9d9c393617b588a5fe567c128ca9c669fe482396a0e68367bfdb8e8aafe`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenDebug.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/debug/MonitorClient.hpp"

namespace haylen::debug {

// The client of the service `haylen.debug.Monitors`, which calls the table of its provider. The monitors that the statistics sample once per frame, at the end of the frame, and show by name with their history.
class MonitorsClient final {
  public:
    static constexpr std::string_view kName = "haylen.debug.Monitors";

    MonitorsClient() = default;
    explicit MonitorsClient(HaylenObject object) noexcept : table(static_cast<const HaylenDebugMonitorsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, MonitorClient monitor, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), monitor.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle monitor) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, monitor, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenDebugMonitorsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::debug
