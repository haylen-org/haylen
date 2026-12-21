// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `c2b7628902fda9e8e9df7c47bafee765fee828904227061ce5983afaa9adbe42`.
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
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->get(self, haylen::core::ContractValues::toC(key), &result, failure.getError());
        failure.check(code, kName, "get");
        return haylen::core::ContractValues::fromC(result);
    }

    void set(std::string_view key, std::string_view value) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->set(self, haylen::core::ContractValues::toC(key), haylen::core::ContractValues::toC(value), failure.getError());
        failure.check(code, kName, "set");
    }

    [[nodiscard]] bool remove(std::string_view key) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, haylen::core::ContractValues::toC(key), &result, failure.getError());
        failure.check(code, kName, "remove");
        return result;
    }

  private:
    const HaylenStoragePreferencesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::storage
