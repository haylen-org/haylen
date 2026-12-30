// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `12d15a961eee6a284f9a91bc93dd9660002878454e73ea13296416c02928f827`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::ui {

// The client of the interface `haylen.ui.Screen`, which calls the table of its provider. A screen of a plugin that the navigation shows in a stack, a tab, a split or a presentation. The navigation builds its GUI from the tree that the screen returns the first time it shows, keeps that GUI while the screen lives and tells the screen each step of its life, after which `remove` ends it and the navigation calls it no more.
class ScreenClient final {
  public:
    static constexpr std::string_view kName = "haylen.ui.Screen";

    ScreenClient() = default;
    explicit ScreenClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiScreenTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->build == nullptr) {
            return "the function \"build\"";
        }
        return {};
    }

    [[nodiscard]] haylen::core::Variant build() const {
        HaylenVariant result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->build(self, &result, failure.getError());
        failure.check(code, kName, "build");
        return haylen::core::ContractValues::fromC(result);
    }

    void appear() const noexcept {
        if (table->appear == nullptr) {
            return;
        }
        table->appear(self);
    }

    void appeared() const noexcept {
        if (table->appeared == nullptr) {
            return;
        }
        table->appeared(self);
    }

    void disappear() const noexcept {
        if (table->disappear == nullptr) {
            return;
        }
        table->disappear(self);
    }

    void disappeared() const noexcept {
        if (table->disappeared == nullptr) {
            return;
        }
        table->disappeared(self);
    }

    void update(float deltaSeconds) const noexcept {
        if (table->update == nullptr) {
            return;
        }
        table->update(self, deltaSeconds);
    }

    [[nodiscard]] bool back() const noexcept {
        if (table->back == nullptr) {
            return false;
        }
        return table->back(self);
    }

    void remove() const noexcept {
        if (table->remove == nullptr) {
            return;
        }
        table->remove(self);
    }

    [[nodiscard]] std::string_view getName() const noexcept {
        if (table->getName == nullptr) {
            return {};
        }
        return haylen::core::ContractValues::fromC(table->getName(self));
    }

  private:
    const HaylenUiScreenTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
