// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `947a827c38e1079d32a70a4f8ee40771d1d99741e7400c400d1e679366bdfc3b`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/StageHookProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.core.StageHook`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeCoreStageHook final : public haylen::core::StageHookProvider {
  public:
    struct Answers {
        std::function<void(const haylen::core::StageHookClient::Context& context)> run;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void run(const haylen::core::StageHookClient::Context& context) override {
        calls.emplace_back("run");
        if (answers.run) {
            answers.run(context);
        }
    }
};

} // namespace haylen::test
