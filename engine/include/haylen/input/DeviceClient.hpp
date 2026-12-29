// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `2a5c04b97c19a4492a3b9870621f3d5df4501976408258c8ada26bf0e9da2120`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenInput.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/Rumble.hpp"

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

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->rumble == nullptr) {
            return "the function \"rumble\"";
        }
        return {};
    }

    void rumble(const haylen::platform::Rumble& rumble) const {
        const HaylenPlatformRumble rumbleValue = haylen::platform::Rumble::toC(rumble);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->rumble(self, &rumbleValue, failure.getError());
        failure.check(code, kName, "rumble");
    }

  private:
    const HaylenInputDeviceTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::input
