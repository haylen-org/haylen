// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `c900ca61515af7f5423e1aa18a6d632a95b2fe2838bc76019436c7f493a9ed95`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/CoverProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.platform.Cover`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformCover final : public haylen::platform::CoverProvider {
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
