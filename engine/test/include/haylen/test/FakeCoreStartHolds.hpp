// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `23b4de466b3d0b1f06007b6fc30a434df043c6e0e2c54dc41cccec0172a7be3a`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/StartHoldsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.core.StartHolds`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeCoreStartHolds final : public haylen::core::StartHoldsProvider {
  public:
    struct Answers {
        std::function<void(const haylen::core::StartHoldsClient::Options& options)> hold;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void hold(const haylen::core::StartHoldsClient::Options& options) override {
        calls.emplace_back("hold");
        if (answers.hold) {
            answers.hold(options);
        }
    }
};

} // namespace haylen::test
