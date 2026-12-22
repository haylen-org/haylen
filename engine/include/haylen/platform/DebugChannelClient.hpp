// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `029fb6a96a1f1099a9e06d838d6499c3a90d00d45de484f129c6b803fc73220f`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.DebugChannel`, which calls the table of its provider. The way of the debugger of a language runtime to its client in development, the editor that `haylen app run --debugger-port` serves through the development server, whose messages reach the runtime through `haylen.core.Application`. Outside development nothing listens, and the frames never halt.
class DebugChannelClient final {
  public:
    static constexpr std::string_view kName = "haylen.platform.DebugChannel";

    DebugChannelClient() = default;
    explicit DebugChannelClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformDebugChannelTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void send(std::string_view message) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->send(self, haylen::core::ContractValues::toC(message), failure.getError());
        failure.check(code, kName, "send");
    }

    [[nodiscard]] bool canHalt() const noexcept {
        return table->canHalt(self);
    }

    [[nodiscard]] bool pumpHalted() const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->pumpHalted(self, &result, failure.getError());
        failure.check(code, kName, "pumpHalted");
        return result;
    }

  private:
    const HaylenPlatformDebugChannelTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
