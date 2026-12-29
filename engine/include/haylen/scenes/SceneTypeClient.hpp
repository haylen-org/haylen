// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `927e1a534070e45c9f8d740b501d46772b061e9bc4048bd5740d958b7a80eb60`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenScenes.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/ProcessMode.hpp"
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

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->render == nullptr && table->ui == nullptr && table->update == nullptr && table->enter == nullptr) {
            return "one of the functions \"render\", \"ui\", \"update\" and \"enter\"";
        }
        return {};
    }

    [[nodiscard]] bool load(HaylenHandle scene, const haylen::core::Variant& parameters) const {
        if (table->load == nullptr) {
            return false;
        }
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->load(self, scene, haylen::core::ContractValues::toC(parameters), &result, failure.getError());
        failure.check(code, kName, "load");
        return result;
    }

    void enter(HaylenHandle scene, const haylen::core::Variant& parameters) const {
        if (table->enter == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->enter(self, scene, haylen::core::ContractValues::toC(parameters), failure.getError());
        failure.check(code, kName, "enter");
    }

    void enterTransitionFinished(HaylenHandle scene) const {
        if (table->enterTransitionFinished == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->enterTransitionFinished(self, scene, failure.getError());
        failure.check(code, kName, "enterTransitionFinished");
    }

    void exitTransitionStarted(HaylenHandle scene) const {
        if (table->exitTransitionStarted == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->exitTransitionStarted(self, scene, failure.getError());
        failure.check(code, kName, "exitTransitionStarted");
    }

    void exit(HaylenHandle scene) const {
        if (table->exit == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->exit(self, scene, failure.getError());
        failure.check(code, kName, "exit");
    }

    void unload(HaylenHandle scene) const {
        if (table->unload == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->unload(self, scene, failure.getError());
        failure.check(code, kName, "unload");
    }

    void covered(HaylenHandle scene) const {
        if (table->covered == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->covered(self, scene, failure.getError());
        failure.check(code, kName, "covered");
    }

    void uncovered(HaylenHandle scene) const {
        if (table->uncovered == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->uncovered(self, scene, failure.getError());
        failure.check(code, kName, "uncovered");
    }

    void paused(HaylenHandle scene) const {
        if (table->paused == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->paused(self, scene, failure.getError());
        failure.check(code, kName, "paused");
    }

    void unpaused(HaylenHandle scene) const {
        if (table->unpaused == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->unpaused(self, scene, failure.getError());
        failure.check(code, kName, "unpaused");
    }

    void fixedUpdate(HaylenHandle scene, float step) const {
        if (table->fixedUpdate == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fixedUpdate(self, scene, step, failure.getError());
        failure.check(code, kName, "fixedUpdate");
    }

    void update(HaylenHandle scene, float delta) const {
        if (table->update == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, scene, delta, failure.getError());
        failure.check(code, kName, "update");
    }

    void lateUpdate(HaylenHandle scene, float delta) const {
        if (table->lateUpdate == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->lateUpdate(self, scene, delta, failure.getError());
        failure.check(code, kName, "lateUpdate");
    }

    void render(HaylenHandle scene) const {
        if (table->render == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->render(self, scene, failure.getError());
        failure.check(code, kName, "render");
    }

    void ui(HaylenHandle scene) const {
        if (table->ui == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->ui(self, scene, failure.getError());
        failure.check(code, kName, "ui");
    }

    [[nodiscard]] bool isTransparent(HaylenHandle scene) const {
        if (table->isTransparent == nullptr) {
            return false;
        }
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->isTransparent(self, scene, &result, failure.getError());
        failure.check(code, kName, "isTransparent");
        return result;
    }

    [[nodiscard]] haylen::core::ProcessMode getProcessMode(HaylenHandle scene) const {
        if (table->getProcessMode == nullptr) {
            return haylen::core::ProcessMode::Inherit;
        }
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getProcessMode(self, scene, &result, failure.getError());
        failure.check(code, kName, "getProcessMode");
        return static_cast<haylen::core::ProcessMode>(result);
    }

  private:
    const HaylenScenesSceneTypeTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::scenes
