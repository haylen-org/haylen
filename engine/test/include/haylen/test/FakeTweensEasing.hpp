// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `23218457f41ce158754b3a0cafb6a96269a4b579d104db7b6266280772e42c5b`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/tweens/EasingProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.tweens.Easing`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeTweensEasing final : public haylen::tweens::EasingProvider {
  public:
    struct Answers {
        std::function<float(float progress)> apply;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] float apply(float progress) noexcept override {
        calls.emplace_back("apply");
        if (answers.apply) {
            return answers.apply(progress);
        }
        return {};
    }
};

} // namespace haylen::test
