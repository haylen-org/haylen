// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `8b3efa307a5c4e3a6f2dfdf6d239616b31488cb57ec5c1f7a0bc2fa02b304d66`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/ui/ScreenClient.hpp"

namespace haylen::ui {

// The client of the interface `haylen.ui.RouteScreens`, which calls the table of its provider. What makes the screens of the routes of a router of `haylen.ui.Routers`.
class RouteScreensClient final {
  public:
    static constexpr std::string_view kName = "haylen.ui.RouteScreens";

    RouteScreensClient() = default;
    explicit RouteScreensClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiRouteScreensTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->makeScreen == nullptr) {
            return "the function \"makeScreen\"";
        }
        if (table->unmatched == nullptr) {
            return "the function \"unmatched\"";
        }
        return {};
    }

    [[nodiscard]] ScreenClient makeScreen(std::string_view route, const haylen::core::Variant& parameters) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->makeScreen(self, haylen::core::ContractValues::toC(route), haylen::core::ContractValues::toC(parameters), &result, failure.getError());
        failure.check(code, kName, "makeScreen");
        failure.requireWhole<ScreenClient>(result, kName, "makeScreen");
        return ScreenClient(result);
    }

    void unmatched(std::string_view link) const noexcept {
        table->unmatched(self, haylen::core::ContractValues::toC(link));
    }

  private:
    const HaylenUiRouteScreensTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
