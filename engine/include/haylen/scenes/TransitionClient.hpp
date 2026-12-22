// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `e1843d5b00845cb052449383a39d08735bb1c048bad92b252287137806b1be88`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenScenes.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::scenes {

// The client of the interface `haylen.scenes.Transition`, which calls the table of its provider. A transition that its maker built whole, the effect that draws it with the easing curve of its progress, such as a transition of scripts with an effect and a curve of its own. The service of the engine takes back the transitions that the engine lends as they are.
class TransitionClient final {
  public:
    static constexpr std::string_view kName = "haylen.scenes.Transition";

    TransitionClient() = default;
    explicit TransitionClient(HaylenObject object) noexcept : table(static_cast<const HaylenScenesTransitionTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void release() const noexcept {
        table->release(self);
    }

  private:
    const HaylenScenesTransitionTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::scenes
