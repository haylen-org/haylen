// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `6b6aa68e8d1fac3efee678bf19306e0526f36cd5212dc98a2fdc83f23edda745`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/TextInputClient.hpp"
#include "haylen/ui/TextInputSessionClient.hpp"

namespace haylen::ui {

// The client of the service `haylen.ui.TextInputSessions`, which calls the table of its provider. The fields of text that plugins draw themselves, which take the text input of the platform from the fields of the GUIs while their session lasts, one at a time.
class TextInputSessionsClient final {
  public:
    static constexpr std::string_view kName = "haylen.ui.TextInputSessions";

    TextInputSessionsClient() = default;
    explicit TextInputSessionsClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiTextInputSessionsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(const platform::TextInputClient::Field& field, TextInputSessionClient session, HaylenOwner owner) const {
        const HaylenPlatformTextInputField fieldValue = platform::TextInputClient::Field::toC(field);
        HaylenHandle result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, &fieldValue, session.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void update(HaylenHandle session, const platform::TextInputClient::Field& field) const {
        const HaylenPlatformTextInputField fieldValue = platform::TextInputClient::Field::toC(field);
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, session, &fieldValue, failure.getError());
        failure.check(code, kName, "update");
    }

    void remove(HaylenHandle session) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, session, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenUiTextInputSessionsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
