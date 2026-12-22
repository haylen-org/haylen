// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `1e9b3a55470dee066958129b24f02a0a900ba38bf68660a96a0509a01da2cea4`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/scenes/SceneProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.scenes.Scene`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeScenesScene final : public haylen::scenes::SceneProvider {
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
