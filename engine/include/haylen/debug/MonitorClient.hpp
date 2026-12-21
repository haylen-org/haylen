// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `d91be04b95d905c7edb88ea3f66a7ec6c541f52e7726b204b555bed4b07b54e9`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenDebug.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::debug {

// The client of the interface `haylen.debug.Monitor`, which calls the table of its provider. A value that the statistics sample once per frame and show with a graph of its recent history, such as the number of enemies or the size of a queue.
class MonitorClient final {
  public:
    static constexpr std::string_view kName = "haylen.debug.Monitor";

    MonitorClient() = default;
    explicit MonitorClient(HaylenObject object) noexcept : table(static_cast<const HaylenDebugMonitorTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] double sample() const {
        double result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->sample(self, &result, failure.getError());
        failure.check(code, kName, "sample");
        return result;
    }

  private:
    const HaylenDebugMonitorTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::debug
