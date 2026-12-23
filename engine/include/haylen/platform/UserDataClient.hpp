// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `afc92226e23a01c638de6cdf4dca7f2140c434d69679d594266d5b3b3828454b`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.UserData`, which calls the table of its provider. The folders where the platform keeps the files of each app, which the runtime of every platform provides and the storage of the engine reads and writes.
class UserDataClient final {
  public:
    static constexpr std::string_view kName = "haylen.platform.UserData";

    UserDataClient() = default;
    explicit UserDataClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformUserDataTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] std::string_view getDirectory(std::string_view identifier) const {
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getDirectory(self, haylen::core::ContractValues::toC(identifier), &result, failure.getError());
        failure.check(code, kName, "getDirectory");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] std::string_view getCacheDirectory(std::string_view identifier) const {
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getCacheDirectory(self, haylen::core::ContractValues::toC(identifier), &result, failure.getError());
        failure.check(code, kName, "getCacheDirectory");
        return haylen::core::ContractValues::fromC(result);
    }

    void persist() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->persist(self, failure.getError());
        failure.check(code, kName, "persist");
    }

    [[nodiscard]] std::string_view getRefusal() const {
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getRefusal(self, &result, failure.getError());
        failure.check(code, kName, "getRefusal");
        return haylen::core::ContractValues::fromC(result);
    }

  private:
    const HaylenPlatformUserDataTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
