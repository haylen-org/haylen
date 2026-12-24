// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `c5f1c2965de5a04e5798ebc36fa5429d99ee06cf5f82ee4f88696028208ca536`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/animation/SkeletonModifiers3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.animation3d.SkeletonModifiers3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAnimation3DSkeletonModifiers3D final : public haylen::animation3d::SkeletonModifiers3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::animation3d::SkeletonModifier3DClient modifier, HaylenOwner owner)> add;
        std::function<void(HaylenHandle modifier)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(std::string_view name, haylen::animation3d::SkeletonModifier3DClient modifier, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, modifier, owner);
        }
        return {};
    }

    void remove(HaylenHandle modifier) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(modifier);
        }
    }
};

} // namespace haylen::test
