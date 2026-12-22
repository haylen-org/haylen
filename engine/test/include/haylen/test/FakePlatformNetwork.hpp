// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `c6cb5fdda39977802b80ed74047a4296d61e6852070f8f01cc8161081a794424`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/NetworkProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.Network`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformNetwork final : public haylen::platform::NetworkProvider {
  public:
    struct Answers {
        std::function<std::string_view()> getRequirement;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::string_view getRequirement() noexcept override {
        calls.emplace_back("getRequirement");
        if (answers.getRequirement) {
            return answers.getRequirement();
        }
        return {};
    }
};

} // namespace haylen::test
