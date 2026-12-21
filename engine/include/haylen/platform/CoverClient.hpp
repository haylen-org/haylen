// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `3d0b1bc5bf97c9c184c5030b635c9637bf5a9a97cfdb997740b79583c06f9178`.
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

    void release() const noexcept {
        table->release(self);
    }

  private:
    const HaylenPlatformCoverTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
