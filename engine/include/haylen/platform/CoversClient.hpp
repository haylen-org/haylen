// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `e204ad73460e6b7197e9a81cdf351bf34b2cf2fd4face7a8cc1ff1eb8a4af168`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/CoverClient.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.Covers`, which calls the table of its provider. The covers of the app by native UI of plugins, such as a share sheet or a dialog of the system. While any cover lasts, the app is inactive, halted and muted. Covers belong to the process, so they outlive the apps that restart under them. The plugin of the runtime provides it.
class CoversClient final {
  public:
    static constexpr std::string_view kName = "haylen.platform.Covers";

    CoversClient() = default;
    explicit CoversClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformCoversTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] CoverClient cover() const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->cover(self, &result, failure.getError());
        failure.check(code, kName, "cover");
        failure.require(result, kName, "cover");
        return CoverClient(result);
    }

  private:
    const HaylenPlatformCoversTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
