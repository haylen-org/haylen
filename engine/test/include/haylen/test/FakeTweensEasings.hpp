// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `3ebb4557ee140278119c3a3bbc0fa819d65088f24cca2d45dd80463dab4636b6`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/tweens/EasingsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.tweens.Easings`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeTweensEasings final : public haylen::tweens::EasingsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::tweens::EasingClient easing, HaylenOwner owner)> add;
        std::function<void(HaylenHandle easing)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(std::string_view name, haylen::tweens::EasingClient easing, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, easing, owner);
        }
        return {};
    }

    void remove(HaylenHandle easing) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(easing);
        }
    }
};

} // namespace haylen::test
