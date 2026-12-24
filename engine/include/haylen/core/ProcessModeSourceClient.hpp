// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `196cdabbdc9306a8e9f2db5300c85fcf1b295942a17fb6c3081ccce606b4505c`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ProcessMode.hpp"

namespace haylen::core {

// The client of the interface `haylen.core.ProcessModeSource`, which calls the table of its provider. The process mode that a timer or a tween of the mode `inherit` follows, such as the mode of the scene that owns it, which can change while the timer or the tween lives.
class ProcessModeSourceClient final {
  public:
    static constexpr std::string_view kName = "haylen.core.ProcessModeSource";

    ProcessModeSourceClient() = default;
    explicit ProcessModeSourceClient(HaylenObject object) noexcept : table(static_cast<const HaylenCoreProcessModeSourceTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->getProcessMode == nullptr) {
            return "the function \"getProcessMode\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    [[nodiscard]] ProcessMode getProcessMode() const noexcept {
        return static_cast<ProcessMode>(table->getProcessMode(self));
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenCoreProcessModeSourceTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::core
