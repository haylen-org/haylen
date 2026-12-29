#pragma once

#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/AppError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/core/SceneLoad.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/platform/Event.hpp"

namespace haylen::test {

// Scene that writes every hook it receives to a shared log as `name:hook`. Its load finishes when the hook returns, waits for a deferral that the test completes, or fails, and it can preload asset groups.
class RecordingScene final : public core::Scene {
  public:
    enum class Load {
        Instant,
        Deferred,
        Failing,
    };

    RecordingScene(std::string label, std::vector<std::string>& entries, bool see = false, core::ProcessMode processMode = core::ProcessMode::Inherit) : name(std::move(label)), log(entries), transparent(see), mode(processMode) {}

    // The scene hears the input of the player from its load until it unloads, while it takes input, and logs it as `name:event`.
    void load(core::Engine& engine, core::SceneLoad& context) override {
        record("load");
        const core::SceneManager& scenes = engine.getService<core::SceneManager>();
        // clang-format off
        engine.getService<input::Input>().listen([this, &scenes](const platform::Event&) {
            if (scenes.isTakingInput(*this)) {
                record("event");
            }
        }, getLifetime());
        // clang-format on
        loadParameters = context.getParameters();

        for (const std::string& group : groups) {
            context.preload(group);
        }

        if (loadMode == Load::Deferred) {
            deferral.emplace(context.defer());
        }

        if (loadMode == Load::Failing) {
            throw core::AppError(name + " cannot load");
        }
    }
    void enter(core::Engine&, const core::Variant& parameters) override {
        enterParameters = parameters;
        record("enter");
    }
    void enterTransitionFinished(core::Engine&) override {
        record("enterTransitionFinished");
    }
    void exitTransitionStarted(core::Engine&) override {
        record("exitTransitionStarted");
    }
    void exit(core::Engine&) override {
        record("exit");
    }
    void unload(core::Engine&) override {
        record("unload");
    }
    void covered(core::Engine&) override {
        record("covered");
    }
    void uncovered(core::Engine&) override {
        record("uncovered");
    }
    void paused(core::Engine&) override {
        record("paused");
    }
    void unpaused(core::Engine&) override {
        record("unpaused");
    }
    void fixedUpdate(core::Engine&, float) override {
        ++fixedSteps;
    }
    void update(core::Engine&, float) override {
        ++updates;
    }
    void lateUpdate(core::Engine&, float) override {
        ++lateUpdates;
    }
    void render(core::Engine&) override {
        ++renders;
    }
    void ui(core::Engine&) override {
        ++uiRenders;
    }
    [[nodiscard]] bool isTransparent() const noexcept override {
        return transparent;
    }
    [[nodiscard]] core::ProcessMode getProcessMode() const override {
        return mode;
    }
    [[nodiscard]] std::string getName() const override {
        return name;
    }

    // Completes or fails the load that waits for its deferral, and throws when no load waits, so a test never acts on a load that did not defer.
    void completeLoad() {
        getDeferral().complete();
    }
    void failLoad(const core::AppError& failure) {
        getDeferral().fail(failure);
    }

    Load loadMode = Load::Instant;
    std::vector<std::string> groups;
    std::optional<core::SceneLoad::Deferral> deferral;
    core::Variant loadParameters;
    core::Variant enterParameters;
    int fixedSteps = 0;
    int updates = 0;
    int lateUpdates = 0;
    int renders = 0;
    int uiRenders = 0;

    // Runs with the log entry of every hook right after it is logged, so a test can act in the middle of a change, such as clearing the stack or failing the hook.
    std::function<void(const std::string& entry)> onHook;

  private:
    [[nodiscard]] core::SceneLoad::Deferral& getDeferral() {
        if (!deferral) {
            throw std::logic_error("The scene \"" + name + "\" holds no deferred load.");
        }

        return *deferral;
    }

    void record(std::string_view hook) {
        const std::string entry = name + ":" + std::string(hook);
        log.push_back(entry);

        if (onHook) {
            onHook(entry);
        }
    }

    std::string name;
    std::vector<std::string>& log;
    bool transparent;
    core::ProcessMode mode;
};

} // namespace haylen::test
