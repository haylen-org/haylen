// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `d330afd3cc1be6af7fc49a399dac36dab3775ba0a94c0b5f0bbd917b1adda71e`.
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
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->capture(self, haylen::core::ContractValues::toC(stored), &result, failure.getError());
        failure.check(code, kName, "capture");
        return haylen::core::ContractValues::fromC(result);
    }

    void apply(std::string_view stored) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->apply(self, haylen::core::ContractValues::toC(stored), failure.getError());
        failure.check(code, kName, "apply");
    }

  private:
    const HaylenStorageSettingsSectionTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::storage
