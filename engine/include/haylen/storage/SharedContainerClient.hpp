// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `3f5a85e844f4d63f2f5e77de29a4447e0efd718834eeeee4bd139edef6e8c4d7`.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenStorage.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/Answer.hpp"

namespace haylen::storage {

// The client of the service `haylen.storage.SharedContainer`, which calls the table of its provider. The folders of the app groups, which the apps of one developer and their extensions, such as a widget, share, so each reads what the others wrote. The runtime of every platform provides it: the container of the application group on Apple platforms, a folder of the app that its own extensions and services share on Android, a folder of each group under the data folder of the user on Windows and Linux, which every app of the user that names the group shares, and a database of each group in the origin of the page on the web, which the apps of one site share.
class SharedContainerClient final {
  public:
    static constexpr std::string_view kName = "haylen.storage.SharedContainer";
    static constexpr std::string_view kAbsent = "This platform keeps no folders of app groups, so the app shares no files with other apps.";

    SharedContainerClient() = default;
    explicit SharedContainerClient(HaylenObject object) noexcept : table(static_cast<const HaylenStorageSharedContainerTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] std::string_view getFolder(std::string_view group) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getFolder(self, haylen::core::ContractValues::toC(group), &result, failure.getError());
        failure.check(code, kName, "getFolder");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] haylen::platform::Answer getAccess(std::string_view group) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        if (table->getAccess == nullptr) {
            return {};
        }
        HaylenPlatformAnswer result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getAccess(self, haylen::core::ContractValues::toC(group), &result, failure.getError());
        failure.check(code, kName, "getAccess");
        return haylen::platform::Answer::fromC(result);
    }

  private:
    const HaylenStorageSharedContainerTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::storage
