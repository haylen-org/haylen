// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `31a5afd40cafdfe3560fc7288d1bd99677c93219f4347f2727f66faa929b3403`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenScenes.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/scenes/EffectFactoryClient.hpp"

namespace haylen::scenes {

// The client of the service `haylen.scenes.Effects`, which calls the table of its provider. The effects of transitions that renderers and plugins add by name, which a change names in `transition` and `makeEffect` of `haylen.scenes.Scenes` makes.
class EffectsClient final {
  public:
    static constexpr std::string_view kName = "haylen.scenes.Effects";

    EffectsClient() = default;
    explicit EffectsClient(HaylenObject object) noexcept : table(static_cast<const HaylenScenesEffectsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, EffectFactoryClient factory, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), factory.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle factory) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, factory, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenScenesEffectsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::scenes
