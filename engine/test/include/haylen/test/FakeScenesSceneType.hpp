// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `32120eaaf8c6f34bc24df1a81aa31abe9eaeafadf8ebe5ff5f96cfb617b3aaaa`.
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
        std::function<void(HaylenHandle scene, const haylen::core::Variant& parameters)> load;
        std::function<void(HaylenHandle scene, const haylen::core::Variant& parameters)> enter;
        std::function<void(HaylenHandle scene)> exit;
        std::function<void(HaylenHandle scene)> unload;
        std::function<void(HaylenHandle scene)> pause;
        std::function<void(HaylenHandle scene)> resume;
        std::function<void(HaylenHandle scene, float step)> fixedUpdate;
        std::function<void(HaylenHandle scene, float delta)> update;
        std::function<void(HaylenHandle scene, float delta)> lateUpdate;
        std::function<void(HaylenHandle scene)> render;
        std::function<void(HaylenHandle scene)> ui;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void load(HaylenHandle scene, const haylen::core::Variant& parameters) override {
        calls.emplace_back("load");
        if (answers.load) {
            answers.load(scene, parameters);
        }
    }

    void enter(HaylenHandle scene, const haylen::core::Variant& parameters) override {
        calls.emplace_back("enter");
        if (answers.enter) {
            answers.enter(scene, parameters);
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
};

} // namespace haylen::test
