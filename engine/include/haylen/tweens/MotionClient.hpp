// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `d1ee9f3fbe80965cec5c4ae940690553bf5a722cfcbc5061db987e82192fa051`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenTweens.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::tweens {

// The client of the interface `haylen.tweens.Motion`, which calls the table of its provider. A shape that one value of a tween follows from its start to its end instead of a straight line, such as a wobble or a path of the plugin, which its factory makes for each value that a tween animates. The tween releases it once it ends.
class MotionClient final {
  public:
    static constexpr std::string_view kName = "haylen.tweens.Motion";

    MotionClient() = default;
    explicit MotionClient(HaylenObject object) noexcept : table(static_cast<const HaylenTweensMotionTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->evaluate == nullptr) {
            return "the function \"evaluate\"";
        }
        if (table->getDistance == nullptr) {
            return "the function \"getDistance\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    [[nodiscard]] haylen::core::Variant evaluate(const haylen::core::Variant& from, const haylen::core::Variant& to, float progress) const {
        HaylenVariant result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->evaluate(self, haylen::core::ContractValues::toC(from), haylen::core::ContractValues::toC(to), progress, &result, failure.getError());
        failure.check(code, kName, "evaluate");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] float getDistance(const haylen::core::Variant& from, const haylen::core::Variant& to) const {
        float result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getDistance(self, haylen::core::ContractValues::toC(from), haylen::core::ContractValues::toC(to), &result, failure.getError());
        failure.check(code, kName, "getDistance");
        return result;
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenTweensMotionTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::tweens
