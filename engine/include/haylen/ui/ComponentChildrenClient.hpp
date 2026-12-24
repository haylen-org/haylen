// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `a7a03d99f3b7ffda42d8a771d2023c7a25ac05c4546e419fb0692f0e05baf023`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::ui {

// The client of the interface `haylen.ui.ComponentChildren`, which calls the table of its provider. The children of a node of a kind of a plugin, which the UI hands the kind while it measures and arranges the node, in the order of the tree.
class ComponentChildrenClient final {
  public:
    static constexpr std::string_view kName = "haylen.ui.ComponentChildren";

    ComponentChildrenClient() = default;
    explicit ComponentChildrenClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiComponentChildrenTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->getCount == nullptr) {
            return "the function \"getCount\"";
        }
        if (table->measure == nullptr) {
            return "the function \"measure\"";
        }
        if (table->place == nullptr) {
            return "the function \"place\"";
        }
        return {};
    }

    [[nodiscard]] std::uint32_t getCount() const noexcept {
        return table->getCount(self);
    }

    [[nodiscard]] haylen::math::Vec2 measure(std::uint32_t index, haylen::math::Vec2 available) const {
        HaylenVec2 result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->measure(self, index, haylen::core::ContractValues::toC(available), &result, failure.getError());
        failure.check(code, kName, "measure");
        return haylen::core::ContractValues::fromC(result);
    }

    void place(std::uint32_t index, haylen::math::Rect2D bounds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->place(self, index, haylen::core::ContractValues::toC(bounds), failure.getError());
        failure.check(code, kName, "place");
    }

  private:
    const HaylenUiComponentChildrenTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
