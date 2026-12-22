// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `a3c9cda6f564078ae314cc9ef48c80b041eb2d6a14a66a41669bca5e308142d7`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/StepHook3DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.physics3d.StepHook3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics3DStepHook3D final : public haylen::physics3d::StepHook3DProvider {
  public:
    struct Answers {
        std::function<void(HaylenHandle world, float deltaSeconds)> run;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void run(HaylenHandle world, float deltaSeconds) override {
        calls.emplace_back("run");
        if (answers.run) {
            answers.run(world, deltaSeconds);
        }
    }
};

} // namespace haylen::test
