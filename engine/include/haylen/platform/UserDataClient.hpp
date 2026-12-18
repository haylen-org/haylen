// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `c03e54cb17c0f179da7b44fa8271f4b8f819af26cffcd785cbf2c2c2f7724e96`.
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
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->getDirectory(self, core::ContractValues::toC(identifier), &result, failure.getError());
        failure.check(code, kName, "getDirectory");
        return core::ContractValues::fromC(result);
    }

    void persist() const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->persist(self, failure.getError());
        failure.check(code, kName, "persist");
    }

    [[nodiscard]] std::string_view getRefusal() const {
        HaylenString result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->getRefusal(self, &result, failure.getError());
        failure.check(code, kName, "getRefusal");
        return core::ContractValues::fromC(result);
    }

  private:
    const HaylenPlatformUserDataTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
