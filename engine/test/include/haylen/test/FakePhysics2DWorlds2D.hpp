// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `41f6a2f710cf9a4a7e8a9153522c4cdad8bdfbbd9b0b1f756f4760a20a9ef896`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/Worlds2DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.physics2d.Worlds2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics2DWorlds2D final : public haylen::physics2d::Worlds2DProvider {
  public:
    struct Answers {
        std::function<void(HaylenSink worlds)> listWorlds;
        std::function<HaylenHandle(HaylenHandle world, haylen::physics2d::Worlds2DClient::StepPhase phase, haylen::physics2d::StepHook2DClient hook, HaylenOwner owner)> addStepHook;
        std::function<void(HaylenHandle hook)> removeStepHook;
        std::function<HaylenHandle(HaylenHandle world, haylen::physics2d::WorldHelper2DClient helper, HaylenOwner owner)> addHelper;
        std::function<void(HaylenHandle helper)> removeHelper;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void listWorlds(HaylenSink worlds) noexcept override {
        calls.emplace_back("listWorlds");
        if (answers.listWorlds) {
            answers.listWorlds(worlds);
        }
    }

    [[nodiscard]] HaylenHandle addStepHook(HaylenHandle world, haylen::physics2d::Worlds2DClient::StepPhase phase, haylen::physics2d::StepHook2DClient hook, HaylenOwner owner) override {
        calls.emplace_back("addStepHook");
        if (answers.addStepHook) {
            return answers.addStepHook(world, phase, hook, owner);
        }
        return {};
    }

    void removeStepHook(HaylenHandle hook) override {
        calls.emplace_back("removeStepHook");
        if (answers.removeStepHook) {
            answers.removeStepHook(hook);
        }
    }

    [[nodiscard]] HaylenHandle addHelper(HaylenHandle world, haylen::physics2d::WorldHelper2DClient helper, HaylenOwner owner) override {
        calls.emplace_back("addHelper");
        if (answers.addHelper) {
            return answers.addHelper(world, helper, owner);
        }
        return {};
    }

    void removeHelper(HaylenHandle helper) override {
        calls.emplace_back("removeHelper");
        if (answers.removeHelper) {
            answers.removeHelper(helper);
        }
    }
};

} // namespace haylen::test
