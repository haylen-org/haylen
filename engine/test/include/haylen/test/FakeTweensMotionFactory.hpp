// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `04f09dd1dff25180bf6834b9c910c19189e2009af3b0bcc67eb731227880d358`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/tweens/MotionFactoryProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.tweens.MotionFactory`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeTweensMotionFactory final : public haylen::tweens::MotionFactoryProvider {
  public:
    struct Answers {
        std::function<haylen::tweens::MotionClient(const haylen::core::Variant& parameters)> make;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::tweens::MotionClient make(const haylen::core::Variant& parameters) override {
        calls.emplace_back("make");
        if (answers.make) {
            return answers.make(parameters);
        }
        return {};
    }
};

} // namespace haylen::test
