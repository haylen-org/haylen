// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `72d68af20feeab46863016700ce0e5289f5e76eee2db0bdb50410beba9152bd3`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::core {

// The client of the service `haylen.core.PluginParameters`, which calls the table of its provider. The values of the parameters of the plugins whose engine parts the program of the process holds, which the kernel provides from the start of the process, before any package opens, so a plugin of the process reads them in its start as a plugin of an engine does.
class PluginParametersClient final {
  public:
    static constexpr std::string_view kName = "haylen.core.PluginParameters";

    PluginParametersClient() = default;
    explicit PluginParametersClient(HaylenObject object) noexcept : table(static_cast<const HaylenCorePluginParametersTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] core::Variant get(std::string_view plugin) const {
        HaylenVariant result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->get(self, core::ContractValues::toC(plugin), &result, failure.getError());
        failure.check(code, kName, "get");
        return core::ContractValues::fromC(result);
    }

  private:
    const HaylenCorePluginParametersTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::core
