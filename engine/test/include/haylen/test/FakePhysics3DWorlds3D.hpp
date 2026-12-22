// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `2742bc5dec2870b8a00ba4106bb089811e33833e430f652028829798974aba6c`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/Worlds3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.physics3d.Worlds3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics3DWorlds3D final : public haylen::physics3d::Worlds3DProvider {
  public:
    struct Answers {
        std::function<void(HaylenSink worlds)> listWorlds;
        std::function<HaylenHandle(HaylenHandle world, haylen::physics3d::Worlds3DClient::StepPhase phase, haylen::physics3d::StepHook3DClient hook, HaylenOwner owner)> addStepHook;
        std::function<void(HaylenHandle hook)> removeStepHook;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void listWorlds(HaylenSink worlds) noexcept override {
        calls.emplace_back("listWorlds");
        if (answers.listWorlds) {
            answers.listWorlds(worlds);
        }
    }

    [[nodiscard]] HaylenHandle addStepHook(HaylenHandle world, haylen::physics3d::Worlds3DClient::StepPhase phase, haylen::physics3d::StepHook3DClient hook, HaylenOwner owner) override {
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
};

} // namespace haylen::test
