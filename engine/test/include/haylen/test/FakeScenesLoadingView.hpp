// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `af2dc5c7048040af22df1cf13484022a131688f8b0c14ab26837a1f85cdc4a47`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/scenes/LoadingViewProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.scenes.LoadingView`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeScenesLoadingView final : public haylen::scenes::LoadingViewProvider {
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
