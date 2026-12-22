// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `c347186eb69806853ceb452b5e0fea21d496249b4d89bfb4c071f8a900765351`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/scenes/TransitionProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.scenes.Transition`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeScenesTransition final : public haylen::scenes::TransitionProvider {
  public:
    struct Answers {
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
