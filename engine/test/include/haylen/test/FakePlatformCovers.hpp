// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `03cf04cdf02cc6d9da8371e283e37af3b95c75bb2b94a46e272491265d44de61`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/CoversProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.Covers`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformCovers final : public haylen::platform::CoversProvider {
  public:
    struct Answers {
        std::function<haylen::platform::CoverClient()> cover;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::platform::CoverClient cover() noexcept override {
        calls.emplace_back("cover");
        if (answers.cover) {
            return answers.cover();
        }
        return {};
    }
};

} // namespace haylen::test
