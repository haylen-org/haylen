// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `c848c16ef1608df5b7baf4eb46cc00bcddae1c2e537edd5773cbc534d2672192`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ai/BehaviorNodeProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.ai.BehaviorNode`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAiBehaviorNode final : public haylen::ai::BehaviorNodeProvider {
  public:
    struct Answers {
        std::function<std::uint32_t()> getMemorySize;
        std::function<haylen::ai::BehaviorStatus(const haylen::ai::BehaviorNodeClient::Step& step)> tick;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::uint32_t getMemorySize() override {
        calls.emplace_back("getMemorySize");
        if (answers.getMemorySize) {
            return answers.getMemorySize();
        }
        return {};
    }

    [[nodiscard]] haylen::ai::BehaviorStatus tick(const haylen::ai::BehaviorNodeClient::Step& step) override {
        calls.emplace_back("tick");
        if (answers.tick) {
            return answers.tick(step);
        }
        return {};
    }
};

} // namespace haylen::test
