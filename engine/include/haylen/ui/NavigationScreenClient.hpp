// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `27b0e70f69d7972a72adfe18ddeadf380ffed794acb7092b94a3fd8a31d9b7a2`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::ui {

// The client of the interface `haylen.ui.NavigationScreen`, which calls the table of its provider. A screen of a plugin that the navigation shows in a stack, a tab, a split or a presentation. The navigation builds its GUI from the tree that the screen returns the first time it shows, keeps that GUI while the screen lives and tells the screen each step of its life, after which `remove` ends it and the navigation calls it no more.
class NavigationScreenClient final {
  public:
    static constexpr std::string_view kName = "haylen.ui.NavigationScreen";

    NavigationScreenClient() = default;
    explicit NavigationScreenClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiNavigationScreenTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] haylen::core::Variant build() const {
        HaylenVariant result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->build(self, &result, failure.getError());
        failure.check(code, kName, "build");
        return haylen::core::ContractValues::fromC(result);
    }

    void appear() const noexcept {
        table->appear(self);
    }

    void appeared() const noexcept {
        table->appeared(self);
    }

    void disappear() const noexcept {
        table->disappear(self);
    }

    void disappeared() const noexcept {
        table->disappeared(self);
    }

    void update(float deltaSeconds) const noexcept {
        table->update(self, deltaSeconds);
    }

    [[nodiscard]] bool back() const noexcept {
        return table->back(self);
    }

    void remove() const noexcept {
        table->remove(self);
    }

  private:
    const HaylenUiNavigationScreenTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
