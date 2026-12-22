// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `4ab826d16deb27aeed31fb4c960d27375b54eb1ddab913b89f49db41ab27d29d`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/tweens/MotionProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.tweens.Motion`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeTweensMotion final : public haylen::tweens::MotionProvider {
  public:
    struct Answers {
        std::function<haylen::core::Variant(const haylen::core::Variant& from, const haylen::core::Variant& to, float progress)> evaluate;
        std::function<float(const haylen::core::Variant& from, const haylen::core::Variant& to)> getDistance;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] const haylen::core::Variant& evaluate(const haylen::core::Variant& from, const haylen::core::Variant& to, float progress) override {
        calls.emplace_back("evaluate");
        evaluateResult = answers.evaluate ? answers.evaluate(from, to, progress) : haylen::core::Variant();
        return evaluateResult;
    }

    [[nodiscard]] float getDistance(const haylen::core::Variant& from, const haylen::core::Variant& to) override {
        calls.emplace_back("getDistance");
        if (answers.getDistance) {
            return answers.getDistance(from, to);
        }
        return {};
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }

  private:
    haylen::core::Variant evaluateResult;
};

} // namespace haylen::test
