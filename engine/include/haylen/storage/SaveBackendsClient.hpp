// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `d6cb179a15da99ba303ad816b1cb5de917e6d29459430322b72f3749425a1529`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenStorage.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/storage/SaveBackendClient.hpp"

namespace haylen::storage {

// The client of the service `haylen.storage.SaveBackends`, which calls the table of its provider. The stores of the save slots outside the device that plugins add by name, which the app names when it pushes and pulls its slots.
class SaveBackendsClient final {
  public:
    static constexpr std::string_view kName = "haylen.storage.SaveBackends";

    SaveBackendsClient() = default;
    explicit SaveBackendsClient(HaylenObject object) noexcept : table(static_cast<const HaylenStorageSaveBackendsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(std::string_view name, SaveBackendClient backend, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), backend.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle backend) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, backend, failure.getError());
        failure.check(code, kName, "remove");
    }

    [[nodiscard]] SaveBackendClient find(std::string_view name) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->find(self, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "find");
        failure.requireWhole<SaveBackendClient>(result, kName, "find");
        return SaveBackendClient(result);
    }

  private:
    const HaylenStorageSaveBackendsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::storage
