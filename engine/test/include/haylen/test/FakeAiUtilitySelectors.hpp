// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `09049bcac6c991b666534b21a833e7d2b812c5d38643a9365e9a4b3217b9f08b`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ai/UtilitySelectorsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.ai.UtilitySelectors`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAiUtilitySelectors final : public haylen::ai::UtilitySelectorsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::ai::UtilitySelectorsClient::Options& options)> create;
        std::function<void(HaylenHandle selector)> release;
        std::function<std::uint32_t(HaylenHandle selector, std::string_view name, float weight)> addOption;
        std::function<std::uint32_t(HaylenHandle selector, std::uint32_t option, const haylen::ai::UtilitySelectorsClient::Consideration& consideration)> addConsideration;
        std::function<void(HaylenHandle selector, std::uint32_t option, std::uint32_t consideration, float value)> setInput;
        std::function<float(HaylenHandle selector, std::uint32_t option)> score;
        std::function<haylen::ai::UtilitySelectorsClient::Choice(HaylenHandle selector)> choose;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::ai::UtilitySelectorsClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    void release(HaylenHandle selector) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(selector);
        }
    }

    [[nodiscard]] std::uint32_t addOption(HaylenHandle selector, std::string_view name, float weight) override {
        calls.emplace_back("addOption");
        if (answers.addOption) {
            return answers.addOption(selector, name, weight);
        }
        return {};
    }

    [[nodiscard]] std::uint32_t addConsideration(HaylenHandle selector, std::uint32_t option, const haylen::ai::UtilitySelectorsClient::Consideration& consideration) override {
        calls.emplace_back("addConsideration");
        if (answers.addConsideration) {
            return answers.addConsideration(selector, option, consideration);
        }
        return {};
    }

    void setInput(HaylenHandle selector, std::uint32_t option, std::uint32_t consideration, float value) override {
        calls.emplace_back("setInput");
        if (answers.setInput) {
            answers.setInput(selector, option, consideration, value);
        }
    }

    [[nodiscard]] float score(HaylenHandle selector, std::uint32_t option) override {
        calls.emplace_back("score");
        if (answers.score) {
            return answers.score(selector, option);
        }
        return {};
    }

    [[nodiscard]] haylen::ai::UtilitySelectorsClient::Choice choose(HaylenHandle selector) override {
        calls.emplace_back("choose");
        if (answers.choose) {
            return answers.choose(selector);
        }
        return {};
    }
};

} // namespace haylen::test
