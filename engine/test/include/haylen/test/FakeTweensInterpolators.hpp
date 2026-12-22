// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `da00869bb42c9c3599a59ec1eb885eaaee12a3faaa7719391c9e6af01e278d03`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/tweens/InterpolatorsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.tweens.Interpolators`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeTweensInterpolators final : public haylen::tweens::InterpolatorsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::tweens::InterpolatorClient interpolator, HaylenOwner owner)> add;
        std::function<void(HaylenHandle interpolator)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::tweens::InterpolatorClient interpolator, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, interpolator, owner);
        }
        return {};
    }

    void remove(HaylenHandle interpolator) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(interpolator);
        }
    }
};

} // namespace haylen::test
