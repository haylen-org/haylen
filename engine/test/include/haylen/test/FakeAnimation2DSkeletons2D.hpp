// The command "haylen engine contract" generates this file from `engine/contract/animation2d.json`, and the digest of the rest of the file is `202a34e4e63e1fed582247029cbbaf85015d360fdf24bef5bf42ec617be8a81d`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/animation/Skeletons2DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.animation2d.Skeletons2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAnimation2DSkeletons2D final : public haylen::animation2d::Skeletons2DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::animation2d::Skeletons2DClient::Options& options)> create;
        std::function<HaylenInstance(HaylenHandle skeleton)> getInstance;
        std::function<HaylenHandle(HaylenInstance instance, HaylenOwner owner)> fromInstance;
        std::function<void(HaylenHandle skeleton)> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::animation2d::Skeletons2DClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle skeleton) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(skeleton);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override {
        calls.emplace_back("fromInstance");
        if (answers.fromInstance) {
            return answers.fromInstance(instance, owner);
        }
        return {};
    }

    void release(HaylenHandle skeleton) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(skeleton);
        }
    }
};

} // namespace haylen::test
