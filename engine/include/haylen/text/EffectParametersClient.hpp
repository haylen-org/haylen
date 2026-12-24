// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `03a31914b28d465969e7a9a497168b429375ae03db0db153c1bc7cd9f7e6265e`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenText.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::text {

// The client of the interface `haylen.text.EffectParameters`, which calls the table of its provider. The attributes of the tag that an effect of rich text runs for, such as the `amp` of `[wave amp=20]`, where a value given as `[name=value]` is the attribute `value`. The engine hands them to the effect for the duration of a call.
class EffectParametersClient final {
  public:
    static constexpr std::string_view kName = "haylen.text.EffectParameters";

    EffectParametersClient() = default;
    explicit EffectParametersClient(HaylenObject object) noexcept : table(static_cast<const HaylenTextEffectParametersTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->has == nullptr) {
            return "the function \"has\"";
        }
        if (table->getText == nullptr) {
            return "the function \"getText\"";
        }
        if (table->getNumber == nullptr) {
            return "the function \"getNumber\"";
        }
        if (table->getColor == nullptr) {
            return "the function \"getColor\"";
        }
        return {};
    }

    [[nodiscard]] bool has(std::string_view key) const noexcept {
        return table->has(self, haylen::core::ContractValues::toC(key));
    }

    [[nodiscard]] std::string_view getText(std::string_view key) const noexcept {
        return haylen::core::ContractValues::fromC(table->getText(self, haylen::core::ContractValues::toC(key)));
    }

    [[nodiscard]] float getNumber(std::string_view key, float byDefault) const {
        float result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getNumber(self, haylen::core::ContractValues::toC(key), byDefault, &result, failure.getError());
        failure.check(code, kName, "getNumber");
        return result;
    }

    [[nodiscard]] haylen::math::Color getColor(std::string_view key, haylen::math::Color byDefault) const {
        HaylenColor result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getColor(self, haylen::core::ContractValues::toC(key), haylen::core::ContractValues::toC(byDefault), &result, failure.getError());
        failure.check(code, kName, "getColor");
        return haylen::core::ContractValues::fromC(result);
    }

  private:
    const HaylenTextEffectParametersTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::text
