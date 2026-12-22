// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `0a02ba8d08f2540a26394cd970630d52a0450b07f3235af0e8ed2e61c3cf4063`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::core {

// The client of the service `haylen.core.AppConfig`, which calls the table of its provider. The sections of `haylen.json` that the plugins of the app read, which the `sections` of their `plugin.json` and the sections that their definitions read name, as the engine read them when the app started.
class AppConfigClient final {
  public:
    static constexpr std::string_view kName = "haylen.core.AppConfig";

    AppConfigClient() = default;
    explicit AppConfigClient(HaylenObject object) noexcept : table(static_cast<const HaylenCoreAppConfigTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] std::string_view getSection(std::string_view name) const noexcept {
        return core::ContractValues::fromC(table->getSection(self, core::ContractValues::toC(name)));
    }

  private:
    const HaylenCoreAppConfigTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::core
