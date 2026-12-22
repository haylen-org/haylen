// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `d3df6019cac2450df3a0db739e9254ec43ea4165314e2d2435d7cfd6f10b58d8`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/ui/PresentationStyleClient.hpp"

namespace haylen::ui {

// The client of the service `haylen.ui.PresentationStyles`, which calls the table of its provider. The styles that presentations name, the built-in `sheet`, `fullScreen`, `dialog`, `drawer` and `popover` and those that the app and its plugins add. The style added last for a name answers, so a plugin covers a built-in style, and the one before it answers again once it leaves. A presentation keeps the style it was presented with and leaves at once if that style leaves before it.
class PresentationStylesClient final {
  public:
    static constexpr std::string_view kName = "haylen.ui.PresentationStyles";

    PresentationStylesClient() = default;
    explicit PresentationStylesClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiPresentationStylesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, PresentationStyleClient style, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), style.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle style) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, style, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenUiPresentationStylesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
