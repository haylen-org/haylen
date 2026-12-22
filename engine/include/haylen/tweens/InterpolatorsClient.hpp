// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `6c05a82aed9b8981d0c2e9bc7272691b4b03979d09dfc5fe54e57606f5c47a91`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenTweens.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/tweens/InterpolatorClient.hpp"

namespace haylen::tweens {

// The client of the service `haylen.tweens.Interpolators`, which calls the table of its provider. The interpolators that plugins add by name, which a tween names in `interpolator` in place of the blend of the kind of its value.
class InterpolatorsClient final {
  public:
    static constexpr std::string_view kName = "haylen.tweens.Interpolators";

    InterpolatorsClient() = default;
    explicit InterpolatorsClient(HaylenObject object) noexcept : table(static_cast<const HaylenTweensInterpolatorsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, InterpolatorClient interpolator, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), interpolator.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle interpolator) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, interpolator, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenTweensInterpolatorsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::tweens
