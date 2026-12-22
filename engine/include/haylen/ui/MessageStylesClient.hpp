// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `37e83fe35d3912c164c25bd6dc523974aece4c079d3f0e2c4611eb49e7f51a1f`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/ui/MessageStyleClient.hpp"

namespace haylen::ui {

// The client of the service `haylen.ui.MessageStyles`, which calls the table of its provider. The styles that messages name, the built-in `toast`, `snackbar` and `banner` and those that the app and its plugins add. The style added last for a name answers, so a plugin covers a built-in style, and the one before it answers again once it leaves. A message keeps the traits of its style from the moment it is shown, so a style that leaves changes no message that shows.
class MessageStylesClient final {
  public:
    static constexpr std::string_view kName = "haylen.ui.MessageStyles";

    MessageStylesClient() = default;
    explicit MessageStylesClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiMessageStylesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, MessageStyleClient style, HaylenOwner owner) const {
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
    const HaylenUiMessageStylesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
