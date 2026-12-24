// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `82592c59e7d10b746fa0a25dcd677dcdcff7e17343510760b62180205869ed2e`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/animation/Skeletons3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.animation3d.Skeletons3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAnimation3DSkeletons3D final : public haylen::animation3d::Skeletons3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::animation3d::Skeletons3DClient::Options& options)> create;
        std::function<HaylenInstance(HaylenHandle skeleton)> getInstance;
        std::function<HaylenHandle(HaylenInstance instance, HaylenOwner owner)> fromInstance;
        std::function<void(HaylenHandle skeleton)> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::animation3d::Skeletons3DClient::Options& options) override {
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
