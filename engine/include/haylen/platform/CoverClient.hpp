// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `0e015fb80c37730818c9a12e94f928d70096117f5b898853a9ee7cd999dbf93d`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::platform {

// The client of the interface `haylen.platform.Cover`, which calls the table of its provider. One cover of the app by native UI of a plugin, such as a share sheet or a dialog of the system, which lasts until it is released.
class CoverClient final {
  public:
    static constexpr std::string_view kName = "haylen.platform.Cover";

    CoverClient() = default;
    explicit CoverClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformCoverTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenPlatformCoverTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
