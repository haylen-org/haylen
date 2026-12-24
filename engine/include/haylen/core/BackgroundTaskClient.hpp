// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `fdd868a2628931334cec3695dcff1598867775e0dd8d260c71a9c503c89440ed`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::core {

// The client of the interface `haylen.core.BackgroundTask`, which calls the table of its provider. A task that the system runs the app for in the background, which the plugin that scheduled it starts, and which tells the system how the app finished it.
class BackgroundTaskClient final {
  public:
    static constexpr std::string_view kName = "haylen.core.BackgroundTask";

    BackgroundTaskClient() = default;
    explicit BackgroundTaskClient(HaylenObject object) noexcept : table(static_cast<const HaylenCoreBackgroundTaskTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->finish == nullptr) {
            return "the function \"finish\"";
        }
        return {};
    }

    void finish(bool succeeded) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->finish(self, succeeded, failure.getError());
        failure.check(code, kName, "finish");
    }

  private:
    const HaylenCoreBackgroundTaskTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::core
