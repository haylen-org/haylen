// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `019df848959256fa862bf7470a080a53a5a928453b265cf8de0a1633800d246b`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/SafeAreaProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.SafeArea`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformSafeArea final : public haylen::platform::SafeAreaProvider {
  public:
    struct Answers {
        std::function<haylen::platform::EdgeInsets()> getInsets;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::platform::EdgeInsets getInsets() noexcept override {
        calls.emplace_back("getInsets");
        if (answers.getInsets) {
            return answers.getInsets();
        }
        return {};
    }
};

} // namespace haylen::test
