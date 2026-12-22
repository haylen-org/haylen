// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `004453f4f739bbef572ef38030bc13b735cb1d64869f0934af0976dfd406d30a`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/ui/NavigationEffectClient.hpp"

namespace haylen::ui {

// The client of the service `haylen.ui.NavigationEffects`, which calls the table of its provider. The effects that the transitions of the navigation name, the built-in `slide`, `fade`, `rise` and `none` and those that the app and its plugins add. The effect added last for a name answers, so a plugin covers a built-in effect, and the one before it answers again once it leaves. A transition that started keeps its effect and ends at once if that effect leaves before it ends.
class NavigationEffectsClient final {
  public:
    static constexpr std::string_view kName = "haylen.ui.NavigationEffects";

    NavigationEffectsClient() = default;
    explicit NavigationEffectsClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiNavigationEffectsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, NavigationEffectClient effect, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), effect.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle effect) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, effect, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenUiNavigationEffectsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
