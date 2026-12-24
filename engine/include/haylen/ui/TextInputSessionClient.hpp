// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `1d5fc911e18ddcde175b8ec695606f3f80aca1f931c74ed71b0462187f9cf835`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/EventQueueClient.hpp"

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

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->edit == nullptr) {
            return "the function \"edit\"";
        }
        if (table->act == nullptr) {
            return "the function \"act\"";
        }
        if (table->end == nullptr) {
            return "the function \"end\"";
        }
        return {};
    }

    void edit(std::string_view text, std::int32_t selectionStart, std::int32_t selectionEnd) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->edit(self, haylen::core::ContractValues::toC(text), selectionStart, selectionEnd, failure.getError());
        failure.check(code, kName, "edit");
    }

    void act(haylen::platform::EventQueueClient::TextAction action) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->act(self, static_cast<std::uint32_t>(action), failure.getError());
        failure.check(code, kName, "act");
    }

    void end() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->end(self, failure.getError());
        failure.check(code, kName, "end");
    }

  private:
    const HaylenUiTextInputSessionTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
