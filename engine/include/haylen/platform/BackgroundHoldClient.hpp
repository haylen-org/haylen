// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `e9ae9b00dc653d5caa8cf5825882af47d4360bd62052a53ece1435abb2bc5e7d`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::platform {

// The client of the interface `haylen.platform.BackgroundHold`, which calls the table of its provider. One hold of the time in the background, which lasts until it is released.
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

    void release() const noexcept {
        table->release(self);
    }

  private:
    const HaylenPlatformBackgroundHoldTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
