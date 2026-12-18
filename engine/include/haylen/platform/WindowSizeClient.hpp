// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `3a0295f7f1d463410a4bd24b7b9f0fdd00356f4ca8e04323e0c5fee6399b6f5f`.
#pragma once

#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.WindowSize`, which calls the table of its provider. The size of a window that the app may ask for on a platform without a desktop to place it on, such as a window of visionOS in the space around the person.
class WindowSizeClient final {
  public:
    static constexpr std::string_view kName = "haylen.platform.WindowSize";
    static constexpr std::string_view kAbsent = "The window of this platform fills its screen and keeps its size, or a desktop places it, so the app asks for no size of its own.";

    WindowSizeClient() = default;
    explicit WindowSizeClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformWindowSizeTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void requestSize(math::Vec2 points) const noexcept {
        if (table == nullptr) {
            return;
        }
        table->requestSize(self, core::ContractValues::toC(points));
    }

  private:
    const HaylenPlatformWindowSizeTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
