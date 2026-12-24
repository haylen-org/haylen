// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `fa35727910798087fad1594ec44069aeba04bd7d7b6dc4cc3e2aae18e3e342d2`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/content/StoreClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContent.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::content {

// The client of the service `haylen.content.Stores`, which calls the table of its provider. The local content stores that plugins of the process add, whose last one added opens the content store of every protected release that the process opens from then on, in the place of the store of the platform, such as the storage of a device that a plugin of a port knows.
class StoresClient final {
  public:
    static constexpr std::string_view kName = "haylen.content.Stores";

    StoresClient() = default;
    explicit StoresClient(HaylenObject object) noexcept : table(static_cast<const HaylenContentStoresTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(StoreClient store, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, store.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle store) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, store, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenContentStoresTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::content
