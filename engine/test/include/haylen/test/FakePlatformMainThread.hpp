// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `be986422dd73125662f88b41007b54f2a2886bb0709fa619e8320bfb002bd27f`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/MainThreadProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.MainThread`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformMainThread final : public haylen::platform::MainThreadProvider {
  public:
    struct Answers {
        std::function<void(HaylenCallback work, const haylen::platform::MainThreadClient::Options& options)> run;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void run(HaylenCallback work, const haylen::platform::MainThreadClient::Options& options) override {
        calls.emplace_back("run");
        if (answers.run) {
            answers.run(work, options);
            return;
        }
        haylen::core::ContractCallback(work).release();
    }
};

} // namespace haylen::test
