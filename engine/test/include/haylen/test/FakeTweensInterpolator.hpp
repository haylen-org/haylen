// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `d7ce47491f7f5a1554efeaef6260d5060d02caa88c048a7cbbf16fe1ee4f8d27`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/tweens/InterpolatorProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.tweens.Interpolator`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeTweensInterpolator final : public haylen::tweens::InterpolatorProvider {
  public:
    struct Answers {
        std::function<haylen::core::Variant(const haylen::core::Variant& from, const haylen::core::Variant& to, float progress)> interpolate;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] const haylen::core::Variant& interpolate(const haylen::core::Variant& from, const haylen::core::Variant& to, float progress) override {
        calls.emplace_back("interpolate");
        interpolateResult = answers.interpolate ? answers.interpolate(from, to, progress) : haylen::core::Variant();
        return interpolateResult;
    }

  private:
    haylen::core::Variant interpolateResult;
};

} // namespace haylen::test
