// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `02492fc8cd1dbcef57839672552baa8b212217940d3d23006e4c40050e4cd0f1`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenScenes.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/scenes/SceneTypeClient.hpp"

namespace haylen::scenes {

// The client of the service `haylen.scenes.SceneTypes`, which calls the table of its provider. The types of scenes that plugins add by name, which `Scenes.push` and `Scenes.replace` make scenes of.
class SceneTypesClient final {
  public:
    static constexpr std::string_view kName = "haylen.scenes.SceneTypes";

    SceneTypesClient() = default;
    explicit SceneTypesClient(HaylenObject object) noexcept : table(static_cast<const HaylenScenesSceneTypesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, SceneTypeClient type, HaylenOwner owner) const {
        HaylenHandle result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, core::ContractValues::toC(name), type.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle type) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, type, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenScenesSceneTypesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::scenes
