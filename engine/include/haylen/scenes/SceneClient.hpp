// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `07efcc183e389293275330d79e18fe54198e6ec601091fa00a0783cc568c4a09`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenScenes.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::scenes {

// The client of the interface `haylen.scenes.Scene`, which calls the table of its provider. A scene that its maker built whole with its hooks, such as a scene of scripts, which a service of scenes puts on its stack or preloads. The service of the engine runs the scenes that the engine lends, those of scripts and those that `Scenes.makeScene` makes of the types that plugins add, and refuses any other with `unsupported`.
class SceneClient final {
  public:
    static constexpr std::string_view kName = "haylen.scenes.Scene";

    SceneClient() = default;
    explicit SceneClient(HaylenObject object) noexcept : table(static_cast<const HaylenScenesSceneTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenScenesSceneTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::scenes
