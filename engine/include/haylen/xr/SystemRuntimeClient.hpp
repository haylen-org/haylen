// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `736abcf4f237308f88e1d53a7838ca4aa716fc4692e52dcc2aa92793753674d4`.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenXr.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/xr/RuntimeClient.hpp"

namespace haylen::xr {

// The client of the service `haylen.xr.SystemRuntime`, which calls the table of its provider. The runtime of XR of the platform, such as WebXR of a browser, which the runtime of the platform provides and the XR plugin adds to `Runtimes` after the runtime `inline` of every engine.
class SystemRuntimeClient final {
  public:
    static constexpr std::string_view kName = "haylen.xr.SystemRuntime";
    static constexpr std::string_view kAbsent = "This platform brings no runtime of XR, so only the runtime `inline` and the runtimes of plugins run sessions.";

    SystemRuntimeClient() = default;
    explicit SystemRuntimeClient(HaylenObject object) noexcept : table(static_cast<const HaylenXrSystemRuntimeTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] RuntimeClient getRuntime() const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getRuntime(self, &result, failure.getError());
        failure.check(code, kName, "getRuntime");
        failure.requireWhole<RuntimeClient>(result, kName, "getRuntime");
        return RuntimeClient(result);
    }

  private:
    const HaylenXrSystemRuntimeTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::xr
