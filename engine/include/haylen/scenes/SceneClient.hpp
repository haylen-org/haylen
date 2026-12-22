// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `79444e0e9aa4d24e1a7b0209dd506d9b362fdf4e0b8b2701039e0c68fe8da2ab`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenScenes.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::scenes {

// The client of the interface `haylen.scenes.Scene`, which calls the table of its provider. A scene that its maker built whole with its hooks, such as a scene of scripts, which a service of scenes puts on its stack or preloads. The service of the engine takes back the scenes that the engine lends as they are.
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

    void release() const noexcept {
        table->release(self);
    }

  private:
    const HaylenScenesSceneTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::scenes
