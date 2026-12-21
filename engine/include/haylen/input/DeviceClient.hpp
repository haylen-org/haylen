// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `3149b8b524d72b08ba3150a91aff5dce51d1f05f0014a6ce5cdb92692dd6a939`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenInput.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::input {

// The client of the interface `haylen.input.Device`, which calls the table of its provider. A device that a plugin adds, which receives what the app sends it.
class DeviceClient final {
  public:
    static constexpr std::string_view kName = "haylen.input.Device";

    DeviceClient() = default;
    explicit DeviceClient(HaylenObject object) noexcept : table(static_cast<const HaylenInputDeviceTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void rumble(float low, float high, float seconds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->rumble(self, low, high, seconds, failure.getError());
        failure.check(code, kName, "rumble");
    }

  private:
    const HaylenInputDeviceTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::input
