// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `e2e6033c3b5e95760604565abbd3816dbd99ce376085debf210c277a8323bc35`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::ui {

// The client of the interface `haylen.ui.TextInputSession`, which calls the table of its provider. A field of text that a plugin draws itself, such as a field of a layer of its own, which edits through the text input of the platform with its input methods and its on-screen keyboard while its session lasts.
class TextInputSessionClient final {
  public:
    static constexpr std::string_view kName = "haylen.ui.TextInputSession";

    TextInputSessionClient() = default;
    explicit TextInputSessionClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiTextInputSessionTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void edit(std::string_view text, std::int32_t selectionStart, std::int32_t selectionEnd) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->edit(self, haylen::core::ContractValues::toC(text), selectionStart, selectionEnd, failure.getError());
        failure.check(code, kName, "edit");
    }

    void submit() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->submit(self, failure.getError());
        failure.check(code, kName, "submit");
    }

    void end() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->end(self, failure.getError());
        failure.check(code, kName, "end");
    }

    void undo() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->undo(self, failure.getError());
        failure.check(code, kName, "undo");
    }

    void redo() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->redo(self, failure.getError());
        failure.check(code, kName, "redo");
    }

  private:
    const HaylenUiTextInputSessionTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
