// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `e32360748c4457fddd430f6f309e84ee27fc527486a44282f2eff8e8fbdc56c2`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/BackgroundHoldsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.BackgroundHolds`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformBackgroundHolds final : public haylen::platform::BackgroundHoldsProvider {
  public:
    struct Answers {
        std::function<haylen::platform::BackgroundHoldClient(HaylenCallback expired, const haylen::platform::BackgroundHoldsClient::Options& options)> hold;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::platform::BackgroundHoldClient hold(HaylenCallback expired, const haylen::platform::BackgroundHoldsClient::Options& options) override {
        calls.emplace_back("hold");
        if (answers.hold) {
            return answers.hold(expired, options);
        }
        haylen::core::ContractCallback(expired).release();
        return {};
    }
};

} // namespace haylen::test
