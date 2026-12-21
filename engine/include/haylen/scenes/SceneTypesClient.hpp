// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `e177581fe915e76d0453451eb827f0f660cd01d412d4530e66412fcb0bce9d9e`.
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
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), type.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle type) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, type, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenScenesSceneTypesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::scenes
