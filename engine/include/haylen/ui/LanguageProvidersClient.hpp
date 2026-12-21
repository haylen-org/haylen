// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `bb86a13121cfaa52a56b81869ae537c8e27ed2633bd7df2e086417813a64f21c`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/ui/LanguageProviderClient.hpp"

namespace haylen::ui {

// The client of the service `haylen.ui.LanguageProviders`, which calls the table of its provider. The providers of the language services of the code editors, each for the name of a language that the editors take from their `language` or the extension of their document. The provider added last for a language answers, and the one before it answers again once it leaves.
class LanguageProvidersClient final {
  public:
    static constexpr std::string_view kName = "haylen.ui.LanguageProviders";

    LanguageProvidersClient() = default;
    explicit LanguageProvidersClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiLanguageProvidersTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view language, LanguageProviderClient provider, const LanguageProviderClient::Capabilities& capabilities, HaylenOwner owner) const {
        const HaylenUiLanguageProviderCapabilities capabilitiesValue = LanguageProviderClient::Capabilities::toC(capabilities);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(language), provider.getObject(), &capabilitiesValue, owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle provider) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, provider, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenUiLanguageProvidersTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
