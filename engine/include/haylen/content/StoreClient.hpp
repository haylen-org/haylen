// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `96c86d137cd12a7f5de9b0767b53774a2125b6f06305a4193bf69a63c230a8d9`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/content/StoreFilesClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContent.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::content {

// The client of the interface `haylen.content.Store`, which calls the table of its provider. Opens the local content stores of apps, such as a storage of a device that a port or a plugin of the process knows. The registry lets the store go once with `release`, and no call reaches it after that.
class StoreClient final {
  public:
    static constexpr std::string_view kName = "haylen.content.Store";

    StoreClient() = default;
    explicit StoreClient(HaylenObject object) noexcept : table(static_cast<const HaylenContentStoreTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->open == nullptr) {
            return "the function \"open\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    [[nodiscard]] StoreFilesClient open(std::string_view identifier) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->open(self, haylen::core::ContractValues::toC(identifier), &result, failure.getError());
        failure.check(code, kName, "open");
        failure.requireWhole<StoreFilesClient>(result, kName, "open");
        return StoreFilesClient(result);
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenContentStoreTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::content
