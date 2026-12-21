// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `acc1a550477d9d9d9e603e9e19e535bb178ffdd9106647780ada0feb93392c48`.
#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenScenes.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::scenes {

// The client of the interface `haylen.scenes.SceneType`, which calls the table of its provider. A type of scene that a plugin adds by name, whose hooks the engine calls for every scene of the type with the handle of the scene, through the states that every scene passes: it loads, enters, is covered while other scenes sit on top, exits and unloads.
class SceneTypeClient final {
  public:
    static constexpr std::string_view kName = "haylen.scenes.SceneType";

    SceneTypeClient() = default;
    explicit SceneTypeClient(HaylenObject object) noexcept : table(static_cast<const HaylenScenesSceneTypeTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void load(HaylenHandle scene, const haylen::core::Variant& parameters) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->load(self, scene, haylen::core::ContractValues::toC(parameters), failure.getError());
        failure.check(code, kName, "load");
    }

    void enter(HaylenHandle scene, const haylen::core::Variant& parameters) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->enter(self, scene, haylen::core::ContractValues::toC(parameters), failure.getError());
        failure.check(code, kName, "enter");
    }

    void exit(HaylenHandle scene) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->exit(self, scene, failure.getError());
        failure.check(code, kName, "exit");
    }

    void unload(HaylenHandle scene) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->unload(self, scene, failure.getError());
        failure.check(code, kName, "unload");
    }

    void pause(HaylenHandle scene) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->pause(self, scene, failure.getError());
        failure.check(code, kName, "pause");
    }

    void resume(HaylenHandle scene) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->resume(self, scene, failure.getError());
        failure.check(code, kName, "resume");
    }

    void fixedUpdate(HaylenHandle scene, float step) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fixedUpdate(self, scene, step, failure.getError());
        failure.check(code, kName, "fixedUpdate");
    }

    void update(HaylenHandle scene, float delta) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, scene, delta, failure.getError());
        failure.check(code, kName, "update");
    }

    void lateUpdate(HaylenHandle scene, float delta) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->lateUpdate(self, scene, delta, failure.getError());
        failure.check(code, kName, "lateUpdate");
    }

    void render(HaylenHandle scene) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->render(self, scene, failure.getError());
        failure.check(code, kName, "render");
    }

    void ui(HaylenHandle scene) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->ui(self, scene, failure.getError());
        failure.check(code, kName, "ui");
    }

  private:
    const HaylenScenesSceneTypeTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::scenes
