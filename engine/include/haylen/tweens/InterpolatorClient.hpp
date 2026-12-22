// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `dab3b8df19c166fdc10c941d3135ba4f2ae5e8c536bcac39eef94888f196a7ad`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenTweens.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::tweens {

// The client of the interface `haylen.tweens.Interpolator`, which calls the table of its provider. A blend of the start and the end of a value that a plugin adds by name, such as colors in a color space of its own or a value of a type of the plugin, which a tween names in `interpolator` in place of the blend of the kind of the value.
class InterpolatorClient final {
  public:
    static constexpr std::string_view kName = "haylen.tweens.Interpolator";

    InterpolatorClient() = default;
    explicit InterpolatorClient(HaylenObject object) noexcept : table(static_cast<const HaylenTweensInterpolatorTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] haylen::core::Variant interpolate(const haylen::core::Variant& from, const haylen::core::Variant& to, float progress) const {
        HaylenVariant result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->interpolate(self, haylen::core::ContractValues::toC(from), haylen::core::ContractValues::toC(to), progress, &result, failure.getError());
        failure.check(code, kName, "interpolate");
        return haylen::core::ContractValues::fromC(result);
    }

  private:
    const HaylenTweensInterpolatorTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::tweens
