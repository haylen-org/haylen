// The command "haylen engine contract" generates this file from `engine/contract/animation2d.json`, and the digest of the rest of the file is `03bd06f6fae27ffdff278e74419e0a6c79e2e5cb80477e82067c00ff99e57673`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/animation/SkeletonModifiers2DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.animation2d.SkeletonModifiers2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAnimation2DSkeletonModifiers2D final : public haylen::animation2d::SkeletonModifiers2DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::animation2d::SkeletonModifier2DClient modifier, HaylenOwner owner)> add;
        std::function<void(HaylenHandle modifier)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::animation2d::SkeletonModifier2DClient modifier, HaylenOwner owner) override {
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
