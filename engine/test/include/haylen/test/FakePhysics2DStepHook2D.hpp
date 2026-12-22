// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `05fc4855e7c03120163f86cd608cf47719aef4162030136271f0ae095f14690d`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/StepHook2DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.physics2d.StepHook2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics2DStepHook2D final : public haylen::physics2d::StepHook2DProvider {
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
