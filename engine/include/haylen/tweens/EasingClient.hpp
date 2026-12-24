// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `a984d5bb4252370098248341c0232f4192d9736a402d06a6dbb8a8030f2104ed`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenTweens.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::tweens {

// The client of the interface `haylen.tweens.Easing`, which calls the table of its provider. An easing curve that a plugin adds by name, which maps the progress of a tween from 0 to 1 onto eased progress.
class EasingClient final {
  public:
    static constexpr std::string_view kName = "haylen.tweens.Easing";

    EasingClient() = default;
    explicit EasingClient(HaylenObject object) noexcept : table(static_cast<const HaylenTweensEasingTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->apply == nullptr) {
            return "the function \"apply\"";
        }
        return {};
    }

    [[nodiscard]] float apply(float progress) const noexcept {
        return table->apply(self, progress);
    }

  private:
    const HaylenTweensEasingTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::tweens
