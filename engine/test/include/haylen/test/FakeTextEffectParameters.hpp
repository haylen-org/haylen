// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `d832ac89387f0964ad4db149f60caf7e7f83f6c3b2f320d7f7041a7fe224643b`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/text/EffectParametersProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.text.EffectParameters`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeTextEffectParameters final : public haylen::text::EffectParametersProvider {
  public:
    struct Answers {
        std::function<bool(std::string_view key)> has;
        std::function<std::string_view(std::string_view key)> getText;
        std::function<float(std::string_view key, float byDefault)> getNumber;
        std::function<haylen::math::Color(std::string_view key, haylen::math::Color byDefault)> getColor;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] bool has(std::string_view key) noexcept override {
        calls.emplace_back("has");
        if (answers.has) {
            return answers.has(key);
        }
        return {};
    }

    [[nodiscard]] std::string_view getText(std::string_view key) noexcept override {
        calls.emplace_back("getText");
        if (answers.getText) {
            return answers.getText(key);
        }
        return {};
    }

    [[nodiscard]] float getNumber(std::string_view key, float byDefault) override {
        calls.emplace_back("getNumber");
        if (answers.getNumber) {
            return answers.getNumber(key, byDefault);
        }
        return {};
    }

    [[nodiscard]] haylen::math::Color getColor(std::string_view key, haylen::math::Color byDefault) override {
        calls.emplace_back("getColor");
        if (answers.getColor) {
            return answers.getColor(key, byDefault);
        }
        return {};
    }
};

} // namespace haylen::test
