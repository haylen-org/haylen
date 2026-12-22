// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `161657357843a3031c78da1148f4aa0a89b67d6720a49bfda694ca3f05f427bf`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenTweens.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/tweens/MotionClient.hpp"

namespace haylen::tweens {

// The client of the interface `haylen.tweens.MotionFactory`, which calls the table of its provider. Makes the motions of one kind that a plugin adds by name, which a tween names in `motion` with the parameters of `motionParameters`.
class MotionFactoryClient final {
  public:
    static constexpr std::string_view kName = "haylen.tweens.MotionFactory";

    MotionFactoryClient() = default;
    explicit MotionFactoryClient(HaylenObject object) noexcept : table(static_cast<const HaylenTweensMotionFactoryTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] MotionClient make(const haylen::core::Variant& parameters) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->make(self, haylen::core::ContractValues::toC(parameters), &result, failure.getError());
        failure.check(code, kName, "make");
        return MotionClient(result);
    }

  private:
    const HaylenTweensMotionFactoryTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::tweens
