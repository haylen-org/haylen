// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `e9d841f9884a14bc3c0af6df5de249a69c8bbee351e2e97a7a5b769e6902eb41`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/scenes/SceneTypeProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.scenes.SceneType`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeScenesSceneType final : public haylen::scenes::SceneTypeProvider {
  public:
    struct Answers {
        std::function<bool(HaylenHandle scene, const haylen::core::Variant& parameters)> load;
        std::function<void(HaylenHandle scene, const haylen::core::Variant& parameters)> enter;
        std::function<void(HaylenHandle scene)> enterTransitionFinished;
        std::function<void(HaylenHandle scene)> exitTransitionStarted;
        std::function<void(HaylenHandle scene)> exit;
        std::function<void(HaylenHandle scene)> unload;
        std::function<void(HaylenHandle scene)> pause;
        std::function<void(HaylenHandle scene)> resume;
        std::function<void(HaylenHandle scene)> paused;
        std::function<void(HaylenHandle scene)> unpaused;
        std::function<void(HaylenHandle scene, float step)> fixedUpdate;
        std::function<void(HaylenHandle scene, float delta)> update;
        std::function<void(HaylenHandle scene, float delta)> lateUpdate;
        std::function<void(HaylenHandle scene)> render;
        std::function<void(HaylenHandle scene)> ui;
        std::function<bool(HaylenHandle scene)> isTransparent;
        std::function<haylen::core::ProcessMode(HaylenHandle scene)> getProcessMode;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] bool load(HaylenHandle scene, const haylen::core::Variant& parameters) override {
        calls.emplace_back("load");
        if (answers.load) {
            return answers.load(scene, parameters);
        }
        return {};
    }

    void enter(HaylenHandle scene, const haylen::core::Variant& parameters) override {
        calls.emplace_back("enter");
        if (answers.enter) {
            answers.enter(scene, parameters);
        }
    }

    void enterTransitionFinished(HaylenHandle scene) override {
        calls.emplace_back("enterTransitionFinished");
        if (answers.enterTransitionFinished) {
            answers.enterTransitionFinished(scene);
        }
    }

    void exitTransitionStarted(HaylenHandle scene) override {
        calls.emplace_back("exitTransitionStarted");
        if (answers.exitTransitionStarted) {
            answers.exitTransitionStarted(scene);
        }
    }

    void exit(HaylenHandle scene) override {
        calls.emplace_back("exit");
        if (answers.exit) {
            answers.exit(scene);
        }
    }

    void unload(HaylenHandle scene) override {
        calls.emplace_back("unload");
        if (answers.unload) {
            answers.unload(scene);
        }
    }

    void pause(HaylenHandle scene) override {
        calls.emplace_back("pause");
        if (answers.pause) {
            answers.pause(scene);
        }
    }

    void resume(HaylenHandle scene) override {
        calls.emplace_back("resume");
        if (answers.resume) {
            answers.resume(scene);
        }
    }

    void paused(HaylenHandle scene) override {
        calls.emplace_back("paused");
        if (answers.paused) {
            answers.paused(scene);
        }
    }

    void unpaused(HaylenHandle scene) override {
        calls.emplace_back("unpaused");
        if (answers.unpaused) {
            answers.unpaused(scene);
        }
    }

    void fixedUpdate(HaylenHandle scene, float step) override {
        calls.emplace_back("fixedUpdate");
        if (answers.fixedUpdate) {
            answers.fixedUpdate(scene, step);
        }
    }

    void update(HaylenHandle scene, float delta) override {
        calls.emplace_back("update");
        if (answers.update) {
            answers.update(scene, delta);
        }
    }

    void lateUpdate(HaylenHandle scene, float delta) override {
        calls.emplace_back("lateUpdate");
        if (answers.lateUpdate) {
            answers.lateUpdate(scene, delta);
        }
    }

    void render(HaylenHandle scene) override {
        calls.emplace_back("render");
        if (answers.render) {
            answers.render(scene);
        }
    }

    void ui(HaylenHandle scene) override {
        calls.emplace_back("ui");
        if (answers.ui) {
            answers.ui(scene);
        }
    }

    [[nodiscard]] bool isTransparent(HaylenHandle scene) override {
        calls.emplace_back("isTransparent");
        if (answers.isTransparent) {
            return answers.isTransparent(scene);
        }
        return {};
    }

    [[nodiscard]] haylen::core::ProcessMode getProcessMode(HaylenHandle scene) override {
        calls.emplace_back("getProcessMode");
        if (answers.getProcessMode) {
            return answers.getProcessMode(scene);
        }
        return {};
    }
};

} // namespace haylen::test
