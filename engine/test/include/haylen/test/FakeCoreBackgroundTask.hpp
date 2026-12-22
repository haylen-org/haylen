// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `2df3c2a291d7620a3f0ab596f717305ee902e99629e3544136b594ee22c029ca`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/BackgroundTaskProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.core.BackgroundTask`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeCoreBackgroundTask final : public haylen::core::BackgroundTaskProvider {
  public:
    struct Answers {
        std::function<void(bool succeeded)> finish;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void finish(bool succeeded) override {
        calls.emplace_back("finish");
        if (answers.finish) {
            answers.finish(succeeded);
        }
    }
};

} // namespace haylen::test
