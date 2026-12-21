// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `1a91e17bfdbff48b8bed4ff3196b9effc2704e1bab0f2f5e65eb801cf71cfe5c`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenStorage.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::storage {

// The client of the interface `haylen.storage.SettingsSection`, which calls the table of its provider. A section of the settings that a subsystem or a plugin keeps for the person in the preferences of the app, under one key, such as the volumes of the audio buses. The section turns its state into JSON and back itself, so the storage knows nothing of it.
class SettingsSectionClient final {
  public:
    static constexpr std::string_view kName = "haylen.storage.SettingsSection";

    SettingsSectionClient() = default;
    explicit SettingsSectionClient(HaylenObject object) noexcept : table(static_cast<const HaylenStorageSettingsSectionTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] std::string_view capture(std::string_view stored) const {
        HaylenString result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->capture(self, core::ContractValues::toC(stored), &result, failure.getError());
        failure.check(code, kName, "capture");
        return core::ContractValues::fromC(result);
    }

    void apply(std::string_view stored) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->apply(self, core::ContractValues::toC(stored), failure.getError());
        failure.check(code, kName, "apply");
    }

  private:
    const HaylenStorageSettingsSectionTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::storage
