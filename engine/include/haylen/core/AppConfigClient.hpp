// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `7c9edd25c9fd1c67cc1c75973b5ffd6ad01f8453eb63bed777f44a86dc948b53`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::core {

// The client of the service `haylen.core.AppConfig`, which calls the table of its provider. The settings that `haylen.json` gives the plugins of the app, and its sections that the definitions of plugins read, as the engine read them when the app started.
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

    [[nodiscard]] std::string_view getSettings(std::string_view plugin) const noexcept {
        return core::ContractValues::fromC(table->getSettings(self, core::ContractValues::toC(plugin)));
    }

    [[nodiscard]] std::string_view getSection(std::string_view name) const noexcept {
        return core::ContractValues::fromC(table->getSection(self, core::ContractValues::toC(name)));
    }

  private:
    const HaylenCoreAppConfigTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::core
