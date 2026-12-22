// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `6b4fd00648ac2e05b9e7b0c0c746cd04c75fced15a65b9b63c8b3c5f8a4aa17e`.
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

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::tweens::EasingClient easing, HaylenOwner owner) override {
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
