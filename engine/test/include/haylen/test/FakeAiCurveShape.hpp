// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `b1eeda161c4b5866667474cf95148cca602fb60f9136d7fa83d1781b72bcb910`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ai/CurveShapeProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.ai.CurveShape`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAiCurveShape final : public haylen::ai::CurveShapeProvider {
  public:
    struct Answers {
        std::function<float(float input, const haylen::ai::CurveShapeClient::Curve& curve)> evaluate;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] float evaluate(float input, const haylen::ai::CurveShapeClient::Curve& curve) override {
        calls.emplace_back("evaluate");
        if (answers.evaluate) {
            return answers.evaluate(input, curve);
        }
        return {};
    }
};

} // namespace haylen::test
