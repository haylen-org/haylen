// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `aa1409037669a4a904de969dbd7025fc097b4510f5b874c2a86058417c318a17`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenInput.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::input {

// The client of the interface `haylen.input.VirtualGamepad`, which calls the table of its provider. A virtual gamepad that a plugin adds, which receives the rumbles that the app sends it.
class VirtualGamepadClient final {
  public:
    static constexpr std::string_view kName = "haylen.input.VirtualGamepad";

    VirtualGamepadClient() = default;
    explicit VirtualGamepadClient(HaylenObject object) noexcept : table(static_cast<const HaylenInputVirtualGamepadTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void rumble(float low, float high, float seconds) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->rumble(self, low, high, seconds, failure.getError());
        failure.check(code, kName, "rumble");
    }

  private:
    const HaylenInputVirtualGamepadTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::input
