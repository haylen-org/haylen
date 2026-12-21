// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `866f14809742643a0bd486991eb5f4c2533e24b907b7426ebbc63a8826450baa`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenStorage.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/storage/SettingsSectionClient.hpp"

namespace haylen::storage {

// The client of the service `haylen.storage.SettingsSections`, which calls the table of its provider. The sections of the settings that subsystems and plugins keep in the preferences. Capturing the settings asks every section for its state, and applying them hands every section what the preferences hold under its key.
class SettingsSectionsClient final {
  public:
    static constexpr std::string_view kName = "haylen.storage.SettingsSections";

    SettingsSectionsClient() = default;
    explicit SettingsSectionsClient(HaylenObject object) noexcept : table(static_cast<const HaylenStorageSettingsSectionsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view key, SettingsSectionClient section, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(key), section.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle section) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, section, failure.getError());
        failure.check(code, kName, "remove");
    }

    void capture() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->capture(self, failure.getError());
        failure.check(code, kName, "capture");
    }

    void apply() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->apply(self, failure.getError());
        failure.check(code, kName, "apply");
    }

  private:
    const HaylenStorageSettingsSectionsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::storage
