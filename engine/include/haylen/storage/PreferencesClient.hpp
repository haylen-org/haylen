// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `98a9cc21d227e2674da2b777a0dd7996a67b221befdde7c66446fe6e8c6116bf`.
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

    [[nodiscard]] bool has(std::string_view key) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->has(self, haylen::core::ContractValues::toC(key), &result, failure.getError());
        failure.check(code, kName, "has");
        return result;
    }

    [[nodiscard]] std::string_view getValues() const {
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getValues(self, &result, failure.getError());
        failure.check(code, kName, "getValues");
        return haylen::core::ContractValues::fromC(result);
    }

    void clear() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->clear(self, failure.getError());
        failure.check(code, kName, "clear");
    }

    [[nodiscard]] bool isDirty() const noexcept {
        return table->isDirty(self);
    }

    void save() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->save(self, failure.getError());
        failure.check(code, kName, "save");
    }

    void load() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->load(self, failure.getError());
        failure.check(code, kName, "load");
    }

  private:
    const HaylenStoragePreferencesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::storage
