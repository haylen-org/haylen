// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `b1f384eb968d5a2ee0449dfa7d533966f7f8ed1fb4d6acd1226786df80f7b136`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::platform {

// The client of the interface `haylen.platform.BackgroundHold`, which calls the table of its provider. One hold of the time in the background, which lasts until its owner ends or it is released.
class BackgroundHoldClient final {
  public:
    static constexpr std::string_view kName = "haylen.platform.BackgroundHold";

    BackgroundHoldClient() = default;
    explicit BackgroundHoldClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformBackgroundHoldTable*>(object.table)), self(object.self) {}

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
    const HaylenPlatformBackgroundHoldTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
