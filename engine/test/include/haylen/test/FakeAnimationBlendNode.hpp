// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `489e76e57eaa7a1f9f06db70b3d5271878f5dbe3be942a1f4d67c44adfb88fdc`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/animation/BlendNodeProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.animation.BlendNode`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAnimationBlendNode final : public haylen::animation::BlendNodeProvider {
  public:
    struct Answers {
        std::function<void(const haylen::animation::BlendNodeClient::Step& step)> evaluate;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void evaluate(const haylen::animation::BlendNodeClient::Step& step) override {
        calls.emplace_back("evaluate");
        if (answers.evaluate) {
            answers.evaluate(step);
        }
    }
};

} // namespace haylen::test
