// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `b4814a0b2905cb2cc2d0d4f41c5230448c97e6ce32bd24b90d0e428a09a4d541`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenStorage.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::storage {

// The client of the service `haylen.storage.ResumeStore`, which calls the table of its provider. The state that brings the app back where it was after the system ended it in the background, as mobile systems do to free memory, in named sections such as `app`, which the scripts keep, and `navigation`, which the navigation of the interface keeps. The built-in store writes each section to the user storage when the app goes to the background and removes it when the app comes back or stops, and keeps it across a restart, so only a launch after the system ended the app, or a restart, finds it. A plugin that provides this service keeps the state elsewhere, such as in the storage of a platform.
class ResumeStoreClient final {
  public:
    // What the launch found of a section from the run before.
    struct Restored {
        static constexpr std::uint64_t kType = HAYLEN_STORAGE_RESUME_STORE_RESTORED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.storage.ResumeStore.Restored";

        std::string_view value{};
        double age{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenStorageResumeStoreRestored toC(const Restored& value) noexcept {
            HaylenStorageResumeStoreRestored result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.value = haylen::core::ContractValues::toC(value.value);
            result.age = value.age;
            return result;
        }
        [[nodiscard]] static Restored fromC(const HaylenStorageResumeStoreRestored& value) noexcept {
            Restored result;
            result.value = haylen::core::ContractValues::fromC(value.value);
            result.age = value.age;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.storage.ResumeStore";

    ResumeStoreClient() = default;
    explicit ResumeStoreClient(HaylenObject object) noexcept : table(static_cast<const HaylenStorageResumeStoreTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void keep(std::string_view section, std::string_view value) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->keep(self, haylen::core::ContractValues::toC(section), haylen::core::ContractValues::toC(value), failure.getError());
        failure.check(code, kName, "keep");
    }

    [[nodiscard]] ResumeStoreClient::Restored getRestored(std::string_view section) const {
        HaylenStorageResumeStoreRestored result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getRestored(self, haylen::core::ContractValues::toC(section), &result, failure.getError());
        failure.check(code, kName, "getRestored");
        return ResumeStoreClient::Restored::fromC(result);
    }

  private:
    const HaylenStorageResumeStoreTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::storage
