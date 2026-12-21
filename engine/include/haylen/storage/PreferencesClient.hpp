// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `ab6ec453c6e521dd69588977ac39db96c0f8991b1e4644d8491800024f1ad323`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenStorage.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::storage {

// The client of the service `haylen.storage.Preferences`, which calls the table of its provider. The preferences of the app, one JSON object whose keys are dotted paths into nested objects, such as `audio.volume.music`. Changes reach the disk when the app goes to the background and when it stops, on the I/O pool.
class PreferencesClient final {
  public:
    static constexpr std::string_view kName = "haylen.storage.Preferences";

    PreferencesClient() = default;
    explicit PreferencesClient(HaylenObject object) noexcept : table(static_cast<const HaylenStoragePreferencesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] std::string_view get(std::string_view key) const {
        HaylenString result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->get(self, core::ContractValues::toC(key), &result, failure.getError());
        failure.check(code, kName, "get");
        return core::ContractValues::fromC(result);
    }

    void set(std::string_view key, std::string_view value) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->set(self, core::ContractValues::toC(key), core::ContractValues::toC(value), failure.getError());
        failure.check(code, kName, "set");
    }

    [[nodiscard]] bool remove(std::string_view key) const {
        bool result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, core::ContractValues::toC(key), &result, failure.getError());
        failure.check(code, kName, "remove");
        return result;
    }

  private:
    const HaylenStoragePreferencesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::storage
