// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `8d82befd082e7de375415bd2081348f3ab8d9621c46f2e9158b2e8b964709575`.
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

    void release() const noexcept {
        table->release(self);
    }

  private:
    const HaylenPlatformBackgroundHoldTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
