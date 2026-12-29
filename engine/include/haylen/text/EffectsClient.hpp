// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `a9f6974ad5b50fd2aa5940271ec471b65a23e34fa893a85f6f87dd583eb3b528`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenText.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/text/EffectClient.hpp"

namespace haylen::text {

// The client of the service `haylen.text.Effects`, which calls the table of its provider. The effects that tags of rich text such as `[wave]` run, next to the effects of the engine. An effect that takes the name of one of the engine answers it, and the full name, such as `[haylen.wave]`, always runs the one of the engine.
class EffectsClient final {
  public:
    static constexpr std::string_view kName = "haylen.text.Effects";

    EffectsClient() = default;
    explicit EffectsClient(HaylenObject object) noexcept : table(static_cast<const HaylenTextEffectsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(std::string_view name, EffectClient effect, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), effect.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle effect) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, effect, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenTextEffectsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::text
