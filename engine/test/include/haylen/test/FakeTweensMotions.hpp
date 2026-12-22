// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `a79bdcc31d4df26d013e8d8a6f558afc4730d09ee5cd55e289c9543a1a0bfe7e`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/tweens/MotionsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.tweens.Motions`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeTweensMotions final : public haylen::tweens::MotionsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::tweens::MotionFactoryClient factory, HaylenOwner owner)> add;
        std::function<void(HaylenHandle factory)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::tweens::MotionFactoryClient factory, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, factory, owner);
        }
        return {};
    }

    void remove(HaylenHandle factory) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(factory);
        }
    }
};

} // namespace haylen::test
