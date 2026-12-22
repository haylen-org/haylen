// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `3ebdf19d6ec7245f67f895a20bf521ee0291f196845fcde6814513b9958af2a6`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/BackgroundHoldProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.platform.BackgroundHold`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformBackgroundHold final : public haylen::platform::BackgroundHoldProvider {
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
