// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `ab6ad09f0505e6e95c20a3c6aaf3d4ce0428ed68cce290df9c73ea74b1761d87`.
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

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::animation3d::SkeletonModifier3DClient modifier, HaylenOwner owner) override {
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
