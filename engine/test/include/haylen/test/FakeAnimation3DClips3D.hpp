// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `07f0679d0a4bfa76c13f1b3ca765cbef4f4275e1eb6445e069a8d74da4f2c281`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/animation/Clips3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.animation3d.Clips3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAnimation3DClips3D final : public haylen::animation3d::Clips3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::animation3d::Clips3DClient::Options& options)> create;
        std::function<HaylenInstance(HaylenHandle clip)> getInstance;
        std::function<HaylenHandle(HaylenInstance instance, HaylenOwner owner)> fromInstance;
        std::function<void(HaylenHandle clip)> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::animation3d::Clips3DClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle clip) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(clip);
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

    void release(HaylenHandle clip) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(clip);
        }
    }
};

} // namespace haylen::test
