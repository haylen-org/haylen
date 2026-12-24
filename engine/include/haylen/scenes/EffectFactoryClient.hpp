// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `a0ce30b551c3ca0db84854641d7ab61daf1290baa61df7c62e95e51cd7459d66`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenScenes.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/scenes/ScenesClient.hpp"
#include "haylen/scenes/TransitionClient.hpp"

namespace haylen::scenes {

// The client of the interface `haylen.scenes.EffectFactory`, which calls the table of its provider. Makes the effect of a transition that a change names, which a renderer or a plugin adds by name, such as the effects of the 2D renderer.
class EffectFactoryClient final {
  public:
    static constexpr std::string_view kName = "haylen.scenes.EffectFactory";

    EffectFactoryClient() = default;
    explicit EffectFactoryClient(HaylenObject object) noexcept : table(static_cast<const HaylenScenesEffectFactoryTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->make == nullptr) {
            return "the function \"make\"";
        }
        return {};
    }

    [[nodiscard]] TransitionClient make(const ScenesClient::EffectOptions& options) const {
        const HaylenScenesScenesEffectOptions optionsValue = ScenesClient::EffectOptions::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->make(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "make");
        return TransitionClient(result);
    }

  private:
    const HaylenScenesEffectFactoryTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::scenes
